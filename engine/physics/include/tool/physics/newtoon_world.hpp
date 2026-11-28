// Newtoon Physics - PhysicsWorld 3D Otimizado:
// - Broad-phase BVH paralelizada por lotes sem alocacoes globais por thread
// - Narrow-phase (esfera/caixa SAT) paralelizada em todos os workers
// - Solver de impulsos sequenciais paralelizado via Graph Coloring (lock-free)
// - Integracao paralela, sono, CCD por raio, eventos Enter/Stay/Exit e raycast.
#pragma once
#include "newtoon_bvh.hpp"
#include "newtoon_convex.hpp"
#include "newtoon_jobs.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <vector>

namespace Newtoon {

class PhysicsWorld {
 public:
  Vec3 gravity{0, -9.81f, 0};
  float fixedDt = 1.f / 60.f;
  int maxStepsPerFrame = 5;        // protecao contra a "espiral da morte" quando o quadro demora
  int solverIterations = 10;
  float baumgarte = 0.2f, slop = 0.005f, restitutionThreshold = 1.f;
  bool enableWarmStarting = true;  // reaproveita impulsos do passo anterior (estabilidade em pilhas)
  float warmStartFactor = 0.85f;
  bool enableIslands = true;       // agrupa corpos em ilhas de simulacao para sono coletivo
  bool enableInterpolation = true; // desative para economizar banda de memoria com 1M+ corpos
  // ---- Politica do passo fixo (acumulador) ----
  // Orcamento de tempo por quadro (ms, soma dos passos). 0 = desligado. Se o quadro ja gastou isso, os passos que
  // faltam sao DESCARTADOS (a simulacao fica em camera lenta em vez de entrar na "espiral da morte": quadro lento ->
  // mais passos -> quadro mais lento). Sempre executa pelo menos 1 passo.
  float stepBudgetMs = 0.f;
  // Passo adaptativo para mundos LENTOS (opt-in, padrao desligado): quando todos os corpos ativos andam abaixo de
  // slowSpeed/slowAngular por slowHoldSteps passos seguidos (e nao ha cinematicos), o passo passa a ser 2x fixedDt
  // (metade dos passos por segundo). O render continua suave porque interpola entre os dois ultimos estados. Basta UM
  // corpo rapido (acima de 2x o limite) para voltar ao passo normal ja no proximo passo.
  bool enableAdaptiveStep = false;
  float slowSpeed = 0.25f;      // m/s: velocidade linear maxima para o mundo contar como lento
  float slowAngular = 1.5f;     // rad/s: idem para a angular
  int slowHoldSteps = 30;       // passos seguidos lentos antes de dobrar o passo (histerese)
  bool emitStayEvents = true;      // false: nao gera um evento Stay por par em contato a cada passo (so Enter/Exit); economiza tempo e memoria com muitos contatos
  bool enableSoftConstraints = true; // Soft Step (Box2D v3 / TGS Soft): estavel com razoes de massa altas
  float contactHertz = 30.f;
  float contactDampingRatio = 1.f;
  std::vector<PhysicsMaterial> materials{PhysicsMaterial{}}; // materialId indexa aqui

  struct Stats {
    int bodies = 0, awake = 0, pairs = 0, contacts = 0, steps = 0, idleSteps = 0, broadphaseBuilds = 0, broadphaseRefits = 0;
    int islands = 0, warmStartedContacts = 0;
    bool hitStepLimit = false;   // o quadro pediu mais passos que maxStepsPerFrame ou que stepBudgetMs (o acumulador foi descartado)
    bool slowStepping = false;   // o passo adaptativo estava ativo (passo = 2x fixedDt) no fim do quadro
    // Cores do solver no ultimo passo com contatos: quantas cores tem contatos e o tamanho do maior bucket.
    int colorsUsed = 0, largestColorBucket = 0;
    // Tempo de parede por fase, somado em todos os passos do quadro (ms). Nao inclui os passos ociosos.
    float integrateMs = 0, prepareMs = 0, broadphaseMs = 0, narrowphaseMs = 0, solverMs = 0, ccdMs = 0, finishMs = 0;
  } stats;

  // Fracao [0, 1] do acumulador entre o ultimo passo fisico e o proximo (para interpolacao de renderizacao).
  // Com o passo adaptativo ativo o intervalo entre estados e 2x fixedDt (stepScale_ = 2), por isso divide por ele.
  float Alpha() const noexcept { const float d = fixedDt * static_cast<float>(stepScale_); return d > 0.f ? std::clamp(acc_ / d, 0.f, 1.f) : 0.f; }

  // Gera poses interpoladas entre o estado anterior ao ultimo Step e o estado atual (para monitores 144Hz/240Hz+).
  void GetInterpolatedTransforms(const std::vector<Transform>& current, std::vector<Transform>& out) const {
    const size_t n = current.size();
    out.resize(n);
    const float a = Alpha();
    if (prevTransforms_.size() != n || a >= 1.f - 1e-5f) {
      out = current;
      return;
    }
    // Paralelo; corpo que nao se mexeu entre os dois estados (parados, dormindo, estaticos) so copia a pose.
    tool::parallelFor(n, 4096, [&](size_t b, size_t e) {
      for (size_t i = b; i < e; ++i) {
        const Transform& p = prevTransforms_[i]; const Transform& c = current[i];
        if (SameVec(p.position, c.position) && p.rotation.x == c.rotation.x && p.rotation.y == c.rotation.y &&
            p.rotation.z == c.rotation.z && p.rotation.w == c.rotation.w) { out[i] = c; continue; }
        out[i].position = Lerp(p.position, c.position, a);
        out[i].rotation = Quat::Nlerp(p.rotation, c.rotation, a);
        out[i].scale = c.scale;
      }
    });
  }

  // ---- LOD de colisao por distancia (cascos convexos) ----
  // Limites do LOD (padrao: <= 20 m 24 pontos, <= 60 m 12, acima 8). Veja chooseColliderLod.
  ColliderLodConfig collisionLod;
  // Define o ponto de foco (camera ou jogador). A cada passo fixo, cada corpo CustomConvex com `hullLods` usa o nivel
  // dado por chooseColliderLod(distancia ao foco). A troca vale a partir do PROXIMO passo fixo, e so troca um ponteiro
  // para um casco ja cacheado (nada e reconstruido aqui, entao nao trava o quadro).
  void setCollisionFocus(const Vec3& pos) { collisionFocus_ = pos; hasCollisionFocus_ = true; }
  // Sem foco o LOD fica desligado: todos os corpos usam o casco mais detalhado.
  void clearCollisionFocus() { hasCollisionFocus_ = false; }
  bool hasCollisionFocus() const { return hasCollisionFocus_; }
  // Quantos pontos tem o casco que o corpo `e` usa agora (0 se nao for casco). Valido apos um passo/Rebuild.
  size_t ActiveHullPoints(Entity e) const { return e < cache_.size() && cache_[e].hull ? cache_[e].hull->points.size() : 0; }

  const std::vector<CollisionEvent>& GetCollisionEvents() const { return events_; }
  void ClearEvents() { events_.clear(); }

  void Simulate(std::vector<Transform>& tf, std::vector<Rigidbody>& rb, const std::vector<Collider>& col, float dt) {
    const size_t n = std::min({tf.size(), rb.size(), col.size()});
    stats = Stats{}; stats.bodies = static_cast<int>(n);
    if (enableInterpolation && prevTransforms_.size() != tf.size()) prevTransforms_ = tf;
    acc_ += std::clamp(dt, 0.f, 0.25f);
    int steps = 0;
    bool budgetHit = false;
    const auto simStart = std::chrono::steady_clock::now();
    for (;;) {
      // Passo adaptativo: 2x fixedDt quando o mundo esta lento (ver enableAdaptiveStep); senao fixedDt.
      const bool slow = enableAdaptiveStep && slowHold_ >= slowHoldSteps && WorldStillSlow(rb);
      const float stepDt = slow ? fixedDt * 2.f : fixedDt;
      if (!(acc_ >= stepDt && steps < maxStepsPerFrame)) break;
      stepScale_ = slow ? 2 : 1;
      Step(tf, rb, col, n, stepDt);   // com enableInterpolation o Step guarda o estado anterior (prevTransforms_) dos corpos que se mexem
      acc_ -= stepDt;
      ++steps;
      stats.slowStepping = slow;
      if (stepBudgetMs > 0.f && acc_ >= stepDt &&
          std::chrono::duration<float, std::milli>(std::chrono::steady_clock::now() - simStart).count() >= stepBudgetMs) { budgetHit = true; break; }
    }
    if (budgetHit) { stats.hitStepLimit = true; acc_ = 0.f; }
    else if (steps == maxStepsPerFrame) { stats.hitStepLimit = acc_ >= fixedDt * static_cast<float>(stepScale_); acc_ = 0.f; }
    stats.steps = steps;
    if (steps == 0 && cache_.size() != n) {
      if (Prepare(tf, rb, col, n)) ++stats.broadphaseBuilds; else ++stats.broadphaseRefits;
    }
  }

  void Rebuild(const std::vector<Transform>& tf, const std::vector<Rigidbody>& rb, const std::vector<Collider>& col) {
    Prepare(tf, rb, col, std::min({tf.size(), rb.size(), col.size()}), true);
  }

  // ---- Consultas espaciais (raycast) ----
  // Valor de QueryTriggerInteraction::UseGlobal: true = raios acertam gatilhos (como o Unity por padrao).
  bool queryTriggersByDefault = true;

  // RAYCAST UNICO: percorre a BVH de broadphase (BVH4) e testa a forma exata de cada folha (caixa, esfera, cilindro,
  // casco convexo). Devolve o acerto MAIS PROXIMO. O raio so ve o estado do ultimo Prepare (passo fixo ou Rebuild).
  RaycastHit Raycast(const Vec3& origin, const Vec3& dirIn, float maxDistance, const RaycastFilter& filter) const {
    RaycastHit best; const Vec3 d = Normalized(dirIn); if (d.SqrMagnitude() < 0.5f) return best;
    float maxT = maxDistance;
    bvh_.RayQuery(origin, d, maxT, [&](Entity e, float& mt) {
      float t; Vec3 nrm;
      // mt encolhe a cada acerto: so formas mais proximas que o melhor ate agora passam.
      if (RayBody(e, origin, d, mt, filter, t, nrm)) { mt = t; best.hit = true; best.distance = t; best.entity = e; best.normal = nrm; best.point = origin + d * t; }
    });
    return best;
  }
  // Atalho de compatibilidade: so ignora uma entidade (camadas todas, gatilhos conforme queryTriggersByDefault).
  RaycastHit Raycast(const Vec3& origin, const Vec3& dir, float maxDistance, Entity ignore = kNoEntity) const {
    RaycastFilter f; f.ignore = ignore;
    return Raycast(origin, dir, maxDistance, f);
  }

  // Todos os acertos ao longo do raio, ORDENADOS por distancia crescente (como o Physics.RaycastAll do Unity).
  // `out` e limpo antes; cada corpo contribui no maximo uma vez (formas convexas). Devolve a quantidade.
  size_t RaycastAll(const Vec3& origin, const Vec3& dirIn, float maxDistance, const RaycastFilter& filter, std::vector<RaycastHit>& out) const {
    out.clear(); const Vec3 d = Normalized(dirIn); if (d.SqrMagnitude() < 0.5f) return 0;
    float maxT = maxDistance;   // fixo: RaycastAll nao encolhe o alcance (nao altera maxT dentro do visitante)
    bvh_.RayQuery(origin, d, maxT, [&](Entity e, float& mt) {
      float t; Vec3 nrm;
      if (!RayBody(e, origin, d, mt, filter, t, nrm)) return;
      RaycastHit h; h.hit = true; h.distance = t; h.entity = e; h.normal = nrm; h.point = origin + d * t; out.push_back(h);
    });
    // Desempate por entidade: resultado deterministico mesmo com distancias iguais.
    std::sort(out.begin(), out.end(), [](const RaycastHit& a, const RaycastHit& b) { return a.distance < b.distance || (a.distance == b.distance && a.entity < b.entity); });
    return out.size();
  }

  // SEM ALOCACAO (como o RaycastNonAlloc do Unity): escreve ate `capacity` acertos no buffer do chamador, ordenados por
  // distancia crescente, e devolve a quantidade. Se houver mais acertos que `capacity`, ficam os MAIS PROXIMOS.
  // Camada, entidade, gatilho e alcance sao aplicados antes do teste exato da forma; a BVH descarta o resto.
  size_t RaycastNonAlloc(const Vec3& origin, const Vec3& dirIn, float maxDistance, const RaycastFilter& filter, RaycastHit* buffer, size_t capacity) const {
    const Vec3 d = Normalized(dirIn); if (buffer == nullptr || capacity == 0 || d.SqrMagnitude() < 0.5f) return 0;
    size_t count = 0; float maxT = maxDistance;
    bvh_.RayQuery(origin, d, maxT, [&](Entity e, float& mt) {
      float t; Vec3 nrm;
      if (!RayBody(e, origin, d, mt, filter, t, nrm)) return;
      RaycastHit h; h.hit = true; h.distance = t; h.entity = e; h.normal = nrm; h.point = origin + d * t;
      // Insercao ordenada no buffer (sem alocar); cheio: so entra se for mais proximo que o ultimo.
      size_t pos = count < capacity ? count : capacity - 1;
      if (count == capacity && !(t < buffer[pos].distance)) return;
      if (count < capacity) ++count;
      while (pos > 0 && buffer[pos - 1].distance > t) { buffer[pos] = buffer[pos - 1]; --pos; }
      buffer[pos] = h;
    });
    return count;
  }

  // LOTE: `count` raios (origens[i], direcoes[i]) com o mesmo alcance e filtro; o resultado do raio i vai para
  // saida[i] (hit=false se nada) -> ordem IDENTICA a da entrada, deterministica, sem alocar por raio. Os raios sao
  // divididos em blocos de `grain` pelo pool persistente (tool::parallelFor via JobSystem); grain >= count roda inline
  // na thread chamadora. Seguro porque a consulta so le o estado do ultimo Prepare/Rebuild.
  void RaycastBatch(const Vec3* origins, const Vec3* directions, size_t count, float maxDistance, const RaycastFilter& filter,
                    RaycastHit* out, size_t grain = 64) const {
    if (count == 0) return;
    JobSystem::Get().ParallelFor(count, std::max<size_t>(grain, 1), [&](size_t b, size_t e) {
      for (size_t i = b; i < e; ++i) out[i] = Raycast(origins[i], directions[i], maxDistance, filter);
    });
  }

  // Referencia O(N) SEM BVH, com o mesmo teste por forma e o mesmo filtro. Existe para validar a BVH nos testes e
  // para medir o ganho; nao use no jogo.
  RaycastHit RaycastBruteForce(const Vec3& origin, const Vec3& dirIn, float maxDistance, const RaycastFilter& filter) const {
    RaycastHit best; const Vec3 d = Normalized(dirIn); if (d.SqrMagnitude() < 0.5f) return best;
    float maxT = maxDistance;
    for (size_t i = 0; i < cache_.size(); ++i) {
      float t; Vec3 nrm;
      if (RayBody(static_cast<Entity>(i), origin, d, maxT, filter, t, nrm)) { maxT = t; best.hit = true; best.distance = t; best.entity = static_cast<Entity>(i); best.normal = nrm; best.point = origin + d * t; }
    }
    return best;
  }

  size_t BodyCount() const { return cache_.size(); }

 private:
  // `hull` != nullptr: forma convexa (c = origem do corpo, e = meias-medidas da AABB local ja escalada, hs = escala).
  struct Shape { Vec3 c; Mat3 R; Vec3 e; float r = 0; bool sphere = false; AABB box; bool valid = false;
                 const ConvexHull* hull = nullptr; float hs[3] = {1.f, 1.f, 1.f};
                 // Cilindro (eixo Y local): raio em `r`, meia altura em `hh`. Colide como prisma convexo (ViewOf) e
                 // e testado analiticamente no raycast.
                 bool cyl = false; float hh = 0.f;
                 // Dados de consulta (raycast): camada e gatilho do collider.
                 uint32_t layer = 0; bool trigger = false; };
  struct ShapeInput { Transform transform; ShapeType type; Vec3 extents, offset, inverseInertia; float radius; bool dynamic;
                      const ConvexHull* hull = nullptr; const HullLodSet* lods = nullptr; Vec3 hullScale{1.f, 1.f, 1.f};
                      float halfHeight = -1.f; uint32_t layer = 0; bool trigger = false; };

  // Meia altura efetiva do cilindro: halfHeight, ou extents.y se halfHeight < 0.
  static float CylHalfHeight(const Collider& c) { return c.halfHeight >= 0.f ? c.halfHeight : c.extents.y; }
  struct Contact {
    Entity a, b;
    Vec3 p, n;
    float depth;
    float e, mu;
    Vec3 ra, rb;
    float normalMass = 0, tangentMass = 0, tangentMass2 = 0, bias = 0, impulseSoftScale = 0, jn = 0, jt1 = 0, jt2 = 0;
    Vec3 t1, t2;
    uint32_t pair = 0;   // indice do par em curPairs_ (antes de ordenar por chave)
  };
  struct PairInfo { Entity a = kNoEntity, b = kNoEntity; Vec3 p, n; float depth = 0, impulse = 0; bool trigger = false; };
  struct Pt { Vec3 p, n; float depth; };
  // Limite de pontos de contato por par (manifold) no caminho caixa-caixa/casco. Mantem os de MAIOR profundidade.
  // Padrao 8 (= comportamento anterior). Testado com 4: os testes de pilha/sono de newtoon_advanced falham
  // (pilha instavel, ilha nao dorme), entao NAO baixe para 4 sem revisar o solver. Menos pontos = menos linhas
  // no solver. Maximo permitido: 8 (tamanho do WarmManifold e do buffer narrowResults_).
  static constexpr size_t kMaxManifoldPoints = 8;

  std::vector<ShapeInput> shapeInputs_;

  // Escolhe o casco do corpo: com foco e conjunto de LODs, pela distancia ao foco; sem foco, o `hull` do collider (ou o
  // nivel mais detalhado). nullptr se o tipo nao for CustomConvex ou o casco nao for um solido valido (cai para caixa).
  const ConvexHull* PickHull(const Transform& t, const Collider& c) const {
    if (c.type != ShapeType::CustomConvex) return nullptr;
    const ConvexHull* h = c.hull;
    if (c.hullLods) {
      if (hasCollisionFocus_) h = c.hullLods->Pick(chooseColliderLod((t.position - collisionFocus_).Magnitude(), collisionLod));
      else if (!h) h = c.hullLods->Max();
    }
    return h && h->Solid() ? h : nullptr;
  }

  static Shape MakeShape(const Transform& t, const Collider& c, const Rigidbody& r, bool active, const ConvexHull* hull = nullptr) {
    Shape s; s.valid = active;
    if (hull) {
      // Casco: pontos no espaco do corpo (offset ignorado). A AABB do mundo vem da caixa local do casco (ConvexHull::bounds).
      s.R = t.rotation.ToMat3(); s.c = t.position; s.hull = hull;
      s.hs[0] = std::fabs(c.hullScale.x); s.hs[1] = std::fabs(c.hullScale.y); s.hs[2] = std::fabs(c.hullScale.z);
      const Vec3 lc = (hull->bounds.min + hull->bounds.max) * 0.5f, he = (hull->bounds.max - hull->bounds.min) * 0.5f;
      const Vec3 hc{lc.x * s.hs[0], lc.y * s.hs[1], lc.z * s.hs[2]};
      s.e = {he.x * s.hs[0], he.y * s.hs[1], he.z * s.hs[2]};
      const Vec3 wc = s.c + s.R * hc;
      const Vec3 ex{std::fabs(s.R.r[0].x) * s.e.x + std::fabs(s.R.r[0].y) * s.e.y + std::fabs(s.R.r[0].z) * s.e.z,
                    std::fabs(s.R.r[1].x) * s.e.x + std::fabs(s.R.r[1].y) * s.e.y + std::fabs(s.R.r[1].z) * s.e.z,
                    std::fabs(s.R.r[2].x) * s.e.x + std::fabs(s.R.r[2].y) * s.e.y + std::fabs(s.R.r[2].z) * s.e.z};
      s.box = {wc - ex, wc + ex};
    } else if (c.type == ShapeType::Sphere) {
      s.sphere = true; s.r = c.radius; s.e = {c.radius, c.radius, c.radius}; s.c = t.position;
      const bool rotateOffset = c.offset.SqrMagnitude() != 0.f;
      const bool anisotropicInertia = r.IsDynamic() &&
          (r.inverseInertiaLocal.x != r.inverseInertiaLocal.y || r.inverseInertiaLocal.y != r.inverseInertiaLocal.z);
      if (rotateOffset || anisotropicInertia) s.R = t.rotation.ToMat3();
      if (rotateOffset) s.c += s.R * c.offset;
      s.box = {s.c - s.e, s.c + s.e};
    } else if (c.type == ShapeType::Cylinder) {
      // Cilindro: raio em r, meia altura em hh; s.e = (r, hh, r) e a AABB do mundo vem da caixa local orientada.
      s.cyl = true; s.r = std::max(c.radius, 1e-4f); s.hh = std::max(CylHalfHeight(c), 1e-4f); s.e = {s.r, s.hh, s.r};
      s.R = t.rotation.ToMat3(); s.c = t.position + s.R * c.offset;
      // AABB exata do cilindro: extensao em cada eixo = |R_y| * hh + r * sqrt(1 - R_y^2) (disco + haste).
      float ex[3];
      for (int k = 0; k < 3; ++k) { const float ay = std::fabs(At(s.R.r[k], 1)); ex[k] = ay * s.hh + s.r * std::sqrt(std::max(0.f, 1.f - ay * ay)); }
      s.box = {s.c - Vec3{ex[0], ex[1], ex[2]}, s.c + Vec3{ex[0], ex[1], ex[2]}};
    } else {
      s.R = t.rotation.ToMat3(); s.c = t.position + s.R * c.offset;
      s.e = c.extents;
      const Vec3 ex{std::fabs(s.R.r[0].x) * s.e.x + std::fabs(s.R.r[0].y) * s.e.y + std::fabs(s.R.r[0].z) * s.e.z,
                    std::fabs(s.R.r[1].x) * s.e.x + std::fabs(s.R.r[1].y) * s.e.y + std::fabs(s.R.r[1].z) * s.e.z,
                    std::fabs(s.R.r[2].x) * s.e.x + std::fabs(s.R.r[2].y) * s.e.y + std::fabs(s.R.r[2].z) * s.e.z};
      s.box = {s.c - ex, s.c + ex};
    }
    s.layer = c.layer; s.trigger = c.isTrigger;
    return s;
  }

  static bool SameVec(const Vec3& a, const Vec3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }
  static bool SameShapeInput(const ShapeInput& a, const Transform& t, const Rigidbody& r, const Collider& c) {
    return SameVec(a.transform.position, t.position) &&
        a.transform.rotation.x == t.rotation.x && a.transform.rotation.y == t.rotation.y &&
        a.transform.rotation.z == t.rotation.z && a.transform.rotation.w == t.rotation.w &&
        a.type == c.type && SameVec(a.extents, c.extents) && SameVec(a.offset, c.offset) &&
        a.radius == c.radius && SameVec(a.inverseInertia, r.inverseInertiaLocal) && a.dynamic == r.IsDynamic() &&
        a.hull == c.hull && a.lods == c.hullLods && SameVec(a.hullScale, c.hullScale) &&
        a.halfHeight == c.halfHeight && a.layer == c.layer && a.trigger == c.isTrigger;
  }

  // True se alguma entrada de forma mudou desde o ultimo Prepare (usado no passo ocioso). Paralelo: com 1M corpos
  // parados a comparacao serial custava mais que todo o resto do passo.
  bool ShapeInputsChanged(const std::vector<Transform>& tf, const std::vector<Rigidbody>& rb,
                          const std::vector<Collider>& col, size_t n) const {
    if (shapeInputs_.size() != n) return true;
    std::atomic<bool> changed{false};
    JobSystem::Get().ParallelFor(n, 8192, [&](size_t b, size_t e) {
      if (changed.load(std::memory_order_relaxed)) return;
      for (size_t i = b; i < e; ++i) {
        if (!SameShapeInput(shapeInputs_[i], tf[i], rb[i], col[i])) { changed.store(true, std::memory_order_relaxed); return; }
      }
    });
    return changed.load();
  }

  static bool SameBox(const AABB& a, const AABB& b) {
    return SameVec(a.min, b.min) && SameVec(a.max, b.max);
  }

  // Atualiza forma (cache_), caixa (boxes_) e entradas guardadas (shapeInputs_) e depois a BVH.
  //  - `list` != nullptr: so examina esses corpos (passo incremental: ativos, recem-adormecidos, cinematicos...).
  //    Os demais corpos NAO sao tocados: a forma deles continua valida porque nada nela mudou.
  //  - `list` == nullptr: examina todos (Rebuild, passo ocioso, mudanca no numero de corpos).
  // Um corpo cujas entradas nao mudaram desde o ultimo calculo e pulado (MakeShape e deterministico, entao o resultado
  // seria identico). So os corpos cuja CAIXA mudou entram no refit parcial da BVH.
  // Retorna true se a BVH foi reconstruida (Build), false se so atualizada (refit).
  bool PrepareBodies(const std::vector<Transform>& tf, const std::vector<Rigidbody>& rb, const std::vector<Collider>& col,
                     size_t n, const std::vector<Entity>* list, bool forceFull = false) {
    // Numero de corpos mudou (ou primeira vez): tudo e recalculado, sem comparar.
    const bool recomputeAll = forceFull || cache_.size() != n || shapeInputs_.size() != n || boxes_.size() != n;
    if (recomputeAll) {
      cache_.resize(n); boxes_.resize(n); shapeInputs_.resize(n); lodBody_.resize(n); wasActive_.assign(n, 1);
      valid_.assign(n, 1);
      list = nullptr;
    }
    constexpr size_t kPrepGrain = 512;
    const size_t count = list ? list->size() : n;
    const size_t numChunks = count > 0 ? (count + kPrepGrain - 1) / kPrepGrain : 0;
    chunkChanged_.resize(numChunks);
    for (size_t c = 0; c < numChunks; ++c) chunkChanged_[c].clear();
    JobSystem::Get().ParallelFor(numChunks, 1, [&](size_t cb, size_t ce) {
      for (size_t c = cb; c < ce; ++c) {
        auto& changed = chunkChanged_[c];
        const size_t b = c * kPrepGrain, e = std::min(count, b + kPrepGrain);
        for (size_t idx = b; idx < e; ++idx) {
          const size_t i = list ? static_cast<size_t>((*list)[idx]) : idx;
          // Entradas iguais e sem LODs de casco (a escolha do nivel depende do foco, que pode ter mudado): a forma de antes ainda vale.
          if (!recomputeAll && SameShapeInput(shapeInputs_[i], tf[i], rb[i], col[i]) && !col[i].hullLods) continue;
          const AABB oldBox = boxes_[i];
          cache_[i] = MakeShape(tf[i], col[i], rb[i], true, PickHull(tf[i], col[i]));
          boxes_[i] = cache_[i].box;
          shapeInputs_[i] = {tf[i], col[i].type, col[i].extents, col[i].offset, rb[i].inverseInertiaLocal, col[i].radius, rb[i].IsDynamic(),
                             col[i].hull, col[i].hullLods, col[i].hullScale, col[i].halfHeight, col[i].layer, col[i].isTrigger};
          lodBody_[i] = col[i].hullLods ? 1 : 0;
          if (!recomputeAll && !SameBox(oldBox, boxes_[i])) changed.push_back(static_cast<Entity>(i));
        }
      }
    });
    prepChanged_.clear();
    for (size_t c = 0; c < numChunks; ++c) prepChanged_.insert(prepChanged_.end(), chunkChanged_[c].begin(), chunkChanged_[c].end());

    // Reconstruir a BVH recupera a qualidade espacial, mas custa O(N log N) (~0,6 s com 1M corpos). Mundo em que a maioria
    // se mexe: a cada 60 refits (como sempre). Mundo quase todo parado (em media menos de 1/4 dos corpos mudou de caixa
    // por passo): so a cada 600, porque a arvore praticamente nao se deforma.
    constexpr std::size_t kRefitRebuildInterval = 60, kRefitRebuildIntervalStatic = 600;
    movedSinceBuild_ += prepChanged_.size();
    const bool mostlyStatic = movedSinceBuild_ * 4 < n * refitSteps_;
    const bool full = recomputeAll || bvh_.Empty() || bvhBodyCount_ != n ||
                      refitSteps_ >= (mostlyStatic ? kRefitRebuildIntervalStatic : kRefitRebuildInterval);
    // Refit parcial quando poucos corpos mudaram; com mais de 1/4 mudados o refit completo (sequencial) e mais barato.
    // Os dois produzem a mesma arvore.
    const bool refitOk = !full && (prepChanged_.size() * 4 > n ? bvh_.Refit(boxes_, valid_) : bvh_.RefitPartial(boxes_, valid_, prepChanged_));
    if (full || !refitOk) {
      bvh_.Build(boxes_, valid_); bvhBodyCount_ = n; refitSteps_ = 0; movedSinceBuild_ = 0; return true;
    }
    ++refitSteps_;
    return false;
  }

  // Versao completa (todos os corpos): Rebuild, passo ocioso e quando o numero de corpos muda.
  bool Prepare(const std::vector<Transform>& tf, const std::vector<Rigidbody>& rb, const std::vector<Collider>& col, size_t n, bool forceFull = false) {
    return PrepareBodies(tf, rb, col, n, nullptr, forceFull);
  }

  // O mundo continua lento? Confere, em paralelo, a velocidade dos corpos que estavam ativos no ultimo passo contra o limite
  // de VOLTA (2x o de entrada: histerese). Pega impulsos aplicados por fora entre os passos em corpos ja ativos; se algum
  // estiver rapido, zera a contagem e o proximo passo e normal. (Um corpo dormindo que recebe AddImpulse so e visto
  // depois do passo em que acorda.)
  bool WorldStillSlow(const std::vector<Rigidbody>& rb) {
    if (kinematicCount_ > 0) { slowHold_ = 0; return false; }
    const float lin2 = slowSpeed * slowSpeed * 4.f, ang2 = slowAngular * slowAngular * 4.f;
    std::atomic<bool> fast{false};
    JobSystem::Get().ParallelFor(activeIndices_.size(), 2048, [&](size_t b, size_t e) {
      if (fast.load(std::memory_order_relaxed)) return;
      for (size_t k = b; k < e; ++k) {
        const Rigidbody& r = rb[activeIndices_[k]];
        if (r.velocity.SqrMagnitude() > lin2 || r.angularVelocity.SqrMagnitude() > ang2) { fast.store(true, std::memory_order_relaxed); return; }
      }
    });
    if (fast.load()) { slowHold_ = 0; return false; }
    return true;
  }

  // ------------------------------------------------------------------ passo fixo otimizado
  void Step(std::vector<Transform>& tf, std::vector<Rigidbody>& rb, const std::vector<Collider>& col, size_t n, float dt) {
    // Cronometro das fases: lap(campo) soma o tempo desde a marca anterior e reinicia a marca. Comeca ANTES da varredura
    // dos corpos, que entra na fase "integrate".
    auto mark = std::chrono::steady_clock::now();
    auto lap = [&mark](float& acc) {
      const auto now = std::chrono::steady_clock::now();
      acc += std::chrono::duration<float, std::milli>(now - mark).count();
      mark = now;
    };
    auto active = [&](size_t i) {
      return (rb[i].IsDynamic() && !rb[i].isSleeping) || (rb[i].isKinematic && rb[i].velocity.SqrMagnitude() > 1e-8f);
    };

    // Varredura PARALELA dos corpos (antes era um laco serial O(n) que tocava todos os Rigidbody): monta a lista de
    // corpos ativos e a lista dos que precisam ter a forma reexaminada neste passo (prepList_). Cada bloco escreve so
    // na propria lista e as listas sao concatenadas em ordem, entao o resultado e identico ao do laco serial.
    // Entram em prepList_: ativos; os que estavam ativos no passo anterior (acabaram de dormir: a pose final mudou);
    // cinematicos (o jogo move o Transform por fora); corpos com LODs de casco (o nivel depende do foco); e 1/kVerifyStride dos
    // demais por passo (rede de seguranca para quem teletransporta um corpo parado sem acorda-lo).
    const bool incremental = cache_.size() == n && shapeInputs_.size() == n && boxes_.size() == n && lodBody_.size() == n &&
                             wasActive_.size() == n && bvhBodyCount_ == n && !bvh_.Empty();
    if (wasActive_.size() != n) wasActive_.assign(n, 1);
    constexpr size_t kScanGrain = 1024;
    constexpr uint32_t kVerifyStride = 32;
    const size_t numScan = n > 0 ? (n + kScanGrain - 1) / kScanGrain : 0;
    chunkActive_.resize(numScan); chunkPrep_.resize(numScan);
    for (size_t c = 0; c < numScan; ++c) { chunkActive_[c].clear(); chunkPrep_[c].clear(); }
    const uint32_t verifyPhase = stepCounter_++;
    std::atomic<size_t> kinematicTotal{0};
    // Mundos pequenos (< 64k corpos): a varredura serial e mais rapida que acordar o pool (grain = numScan roda inline).
    JobSystem::Get().ParallelFor(numScan, n < 65536 ? std::max<size_t>(numScan, 1) : 1, [&](size_t cb, size_t ce) {
      for (size_t c = cb; c < ce; ++c) {
        auto& act = chunkActive_[c]; auto& prep = chunkPrep_[c];
        const size_t b = c * kScanGrain, e = std::min(n, b + kScanGrain);
        size_t kin = 0;
        for (size_t i = b; i < e; ++i) {
          if (rb[i].isKinematic) ++kin;
          const bool a = active(i);
          if (a) act.push_back(static_cast<Entity>(i));
          if (incremental) {
            if (a || wasActive_[i] || rb[i].isKinematic || lodBody_[i] || ((static_cast<uint32_t>(i) + verifyPhase) % kVerifyStride) == 0)
              prep.push_back(static_cast<Entity>(i));
          }
          wasActive_[i] = a ? 1 : 0;
        }
        kinematicTotal.fetch_add(kin, std::memory_order_relaxed);
      }
    });
    kinematicCount_ = kinematicTotal.load();
    activeIndices_.clear(); prepList_.clear();
    for (size_t c = 0; c < numScan; ++c) {
      activeIndices_.insert(activeIndices_.end(), chunkActive_[c].begin(), chunkActive_[c].end());
      prepList_.insert(prepList_.end(), chunkPrep_[c].begin(), chunkPrep_[c].end());
    }
    const bool hasActiveBody = !activeIndices_.empty();
    // Estado anterior para a interpolacao de render: so dos corpos que podem ter se mexido (os de prepList_: ativos,
    // recem-adormecidos, cinematicos...). Os outros estao parados e a pose anterior ja e igual a atual. Antes copiava
    // os N transforms a cada passo (40 MB por passo com 1M corpos).
    if (enableInterpolation && prevTransforms_.size() == tf.size()) {
      if (incremental) {
        JobSystem::Get().ParallelFor(prepList_.size(), 2048, [&](size_t b, size_t e) { for (size_t k = b; k < e; ++k) prevTransforms_[prepList_[k]] = tf[prepList_[k]]; });
      } else {
        prevTransforms_.assign(tf.begin(), tf.end());
      }
    }
    if (!hasActiveBody && ShapeInputsChanged(tf, rb, col, n)) {
      if (Prepare(tf, rb, col, n)) ++stats.broadphaseBuilds; else ++stats.broadphaseRefits;
    }
    if (!hasActiveBody) {
      curPairs_.clear();
      for (const auto& kv : prevPairs_)
        events_.push_back({kv.info.a, kv.info.b, {}, {}, 0.f, CollisionType::Exit, kv.info.trigger});
      prevPairs_.clear();
      ++stats.idleSteps;
      TrimEvents();
      return;
    }

    // 1) Velocidades (paralelo, apenas corpos ativos): gravidade, forcas, arrasto
    const size_t activeCount = activeIndices_.size();
    JobSystem::Get().ParallelFor(activeCount, 512, [&](size_t b, size_t e) {
      for (size_t idx = b; idx < e; ++idx) {
        const Entity i = activeIndices_[idx];
        Rigidbody& r = rb[i];
        r.grounded = false;
        if (!r.IsDynamic()) { r.forceAccumulator = r.torqueAccumulator = {}; continue; }
        const Vec3 g = r.overrideGravity ? r.gravity : gravity;
        if (r.useGravity) r.velocity += g * (r.gravityScale * dt);
        r.velocity += r.forceAccumulator * (r.inverseMass * dt);
        if (!r.freezeRotation && r.torqueAccumulator.SqrMagnitude() != 0.f)
          r.angularVelocity += InvInertiaWorld(r, tf[i].rotation.ToMat3()) * r.torqueAccumulator * dt;
        r.forceAccumulator = r.torqueAccumulator = {};
        r.velocity *= 1.f / (1.f + r.linearDamping * dt);
        r.angularVelocity *= 1.f / (1.f + r.angularDamping * dt);
        if (r.freezeRotation) r.angularVelocity = {};
      }
    });

    lap(stats.integrateMs);

    // 2) Formas + BVH (incremental: so os corpos de prepList_; sem a lista valida, todos)
    if (PrepareBodies(tf, rb, col, n, incremental ? &prepList_ : nullptr)) ++stats.broadphaseBuilds; else ++stats.broadphaseRefits;
    lap(stats.prepareMs);

    // 3) Broad-phase PARALELA (apenas corpos ativos consultam a BVH)
    constexpr size_t kBroadGrain = 128;
    const size_t numBroadChunks = activeCount > 0 ? (activeCount + kBroadGrain - 1) / kBroadGrain : 0;
    chunkPairs_.resize(numBroadChunks);
    for (size_t c = 0; c < numBroadChunks; ++c) chunkPairs_[c].clear();

    JobSystem::Get().ParallelFor(numBroadChunks, 1, [&](size_t cb, size_t ce) {
      for (size_t c = cb; c < ce; ++c) {
        auto& localPairs = chunkPairs_[c];
        const size_t b = c * kBroadGrain;
        const size_t e = std::min(activeCount, b + kBroadGrain);
        for (size_t idx = b; idx < e; ++idx) {
          const Entity i = activeIndices_[idx];
          bvh_.Query(boxes_[i], [&](Entity j) {
            if (j == i) return;
            if (j < i && active(j)) return; // par ja visto do outro lado
            if (rb[i].IsStatic() && rb[j].IsStatic()) return;
            localPairs.push_back({i, j});
          });
        }
      }
    });

    pairs_.clear();
    size_t totalPairs = 0;
    for (size_t c = 0; c < numBroadChunks; ++c) totalPairs += chunkPairs_[c].size();
    pairs_.reserve(totalPairs);
    for (size_t c = 0; c < numBroadChunks; ++c) {
      pairs_.insert(pairs_.end(), chunkPairs_[c].begin(), chunkPairs_[c].end());
    }
    stats.pairs += static_cast<int>(pairs_.size());
    lap(stats.broadphaseMs);

    // 4) Narrow-phase PARALELA (zero alocacoes por par: buffer inline de 8 pontos)
    const size_t pairCount = pairs_.size();
    narrowResults_.resize(pairCount);
    JobSystem::Get().ParallelFor(pairCount, 128, [&](size_t b, size_t e) {
      std::vector<Pt> localPts;
      localPts.reserve(8);
      for (size_t idx = b; idx < e; ++idx) {
        auto& res = narrowResults_[idx];
        res.count = 0;
        const Entity a = pairs_[idx].first, bEnt = pairs_[idx].second;
        if (!Collide(cache_[a], cache_[bEnt], localPts)) continue;
        res.trig = (col[a].isTrigger || col[bEnt].isTrigger) ? 1 : 0;   // calculado aqui (paralelo) para a consolidacao
        const uint8_t cnt = static_cast<uint8_t>(std::min<size_t>(localPts.size(), 8));
        res.count = cnt;
        for (uint8_t k = 0; k < cnt; ++k) res.pts[k] = localPts[k];
        localPts.clear();
      }
    });

    // Consolidacao dos contatos. Antes era um unico laco serial (~25% da narrowphase); agora e em duas passadas paralelas
    // (contar por bloco, preencher em posicoes ja reservadas) e a ordem de contacts_/curPairs_ e a MESMA de antes
    // (ordem dos pares). So o acordar de corpos dormindo continua serial, porque depende da ordem (acorda em cadeia).
    constexpr size_t kConsGrain = 256;
    const size_t numCons = pairCount > 0 ? (pairCount + kConsGrain - 1) / kConsGrain : 0;
    consPairs_.assign(numCons + 1, 0); consContacts_.assign(numCons + 1, 0);
    JobSystem::Get().ParallelFor(numCons, 1, [&](size_t cb, size_t ce) {
      for (size_t c = cb; c < ce; ++c) {
        size_t np = 0, nc = 0;
        const size_t b = c * kConsGrain, e = std::min(pairCount, b + kConsGrain);
        for (size_t idx = b; idx < e; ++idx) {
          const NarrowResult& r = narrowResults_[idx];
          if (r.count == 0) continue;
          ++np; if (!r.trig) nc += r.count;
        }
        consPairs_[c + 1] = np; consContacts_[c + 1] = nc;
      }
    });
    for (size_t c = 0; c < numCons; ++c) { consPairs_[c + 1] += consPairs_[c]; consContacts_[c + 1] += consContacts_[c]; }
    curPairs_.resize(consPairs_[numCons]);
    contacts_.resize(consContacts_[numCons]);
    JobSystem::Get().ParallelFor(numCons, 1, [&](size_t cb, size_t ce) {
      for (size_t c = cb; c < ce; ++c) {
        size_t pOut = consPairs_[c], cOut = consContacts_[c];
        const size_t b = c * kConsGrain, e = std::min(pairCount, b + kConsGrain);
        for (size_t idx = b; idx < e; ++idx) {
          const auto& res = narrowResults_[idx];
          if (res.count == 0) continue;
          const Entity a = pairs_[idx].first, b2 = pairs_[idx].second;
          const bool trig = res.trig != 0;
          PairInfo info;
          info.a = a; info.b = b2; info.trigger = trig;
          info.p = res.pts[0].p; info.n = res.pts[0].n; info.depth = res.pts[0].depth;
          if (!trig) {
            const PhysicsMaterial& ma = Mat(col[a].materialId);
            const PhysicsMaterial& mb = Mat(col[b2].materialId);
            const float mu = Combine(ma.frictionCombine, ma.friction, mb.friction);
            const float bounce = Combine(ma.bounceCombine, ma.bounciness, mb.bounciness);
            for (uint8_t kIdx = 0; kIdx < res.count; ++kIdx) {
              const Pt& pt = res.pts[kIdx];
              Contact k{};
              k.a = a; k.b = b2; k.p = pt.p; k.n = pt.n; k.depth = pt.depth; k.e = bounce; k.mu = mu;
              k.pair = static_cast<uint32_t>(pOut);   // indice em curPairs_: acumula o impulso depois do solver sem busca
              contacts_[cOut++] = k;
            }
          }
          curPairs_[pOut++] = PairEntry{Key(a, b2), info};
        }
      }
    });
    // Serial e na ordem dos pares: acordar corpos dormindo (em cadeia) e marcar "no chao".
    for (size_t idx = 0; idx < pairCount; ++idx) {
      const auto& res = narrowResults_[idx];
      if (res.count == 0 || res.trig) continue;
      const Entity a = pairs_[idx].first, b = pairs_[idx].second;
      if (rb[a].isSleeping && active(b)) rb[a].WakeUp();
      if (rb[b].isSleeping && active(a)) rb[b].WakeUp();
      if (c0Up(res.pts[0].n) > 0.7f) { rb[b].grounded = true; rb[b].groundNormal = res.pts[0].n; }
      if (c0Up(res.pts[0].n) < -0.7f) { rb[a].grounded = true; rb[a].groundNormal = -res.pts[0].n; }
    }
    // curPairs_ so e ordenado por chave DEPOIS do solver (o solver nao o usa; assim cada contato acumula o impulso no
    // seu par pelo indice `pair`, sem busca binaria).
    stats.contacts += static_cast<int>(contacts_.size());
    lap(stats.narrowphaseMs);

    // 5) Solver PARALELO via Graph Coloring (sem mutexes nem condicoes de corrida)
    ++frameStamp_;
    if (frameStamp_ == 0) {
      invIwStamp_.assign(n, 0);
      islandStamp_.assign(n, 0);
      frameStamp_ = 1;
    }
    if (!contacts_.empty()) {
      if (invIw_.size() < n) { invIw_.resize(n); invIwStamp_.resize(n, 0); }
      // Inercia no mundo: a lista de corpos distintos e montada em serie (barato: so o carimbo) e o calculo (a parte
      // cara) roda em paralelo. Cada corpo aparece uma vez na lista, entao nao ha escrita concorrente no mesmo slot.
      invIwList_.clear();
      for (const Contact& c : contacts_) {
        if (invIwStamp_[c.a] != frameStamp_) { invIwStamp_[c.a] = frameStamp_; invIwList_.push_back(c.a); }
        if (invIwStamp_[c.b] != frameStamp_) { invIwStamp_[c.b] = frameStamp_; invIwList_.push_back(c.b); }
      }
      JobSystem::Get().ParallelFor(invIwList_.size(), 512, [&](size_t b, size_t e) {
        for (size_t k = b; k < e; ++k) { const Entity id = invIwList_[k]; invIw_[id] = InvInertiaWorld(rb[id], cache_[id].R); }
      });

      PreSolve(tf, rb, dt);
      if (enableWarmStarting) ApplyWarmStart(rb);

      // Particiona os contatos em cores independentes
      colorGraph_.Build(contacts_, rb, n);
      stats.colorsUsed = 0; stats.largestColorBucket = 0;
      for (const auto& bucket : colorGraph_.buckets) {
        if (bucket.empty()) continue;
        ++stats.colorsUsed;
        stats.largestColorBucket = std::max(stats.largestColorBucket, static_cast<int>(bucket.size()));
      }

      for (int it = 0; it < solverIterations; ++it) {
        SolveContactsColored(rb);
      }

      // Impulso acumulado por par (eventos) e novo cache de warm start. Cada contato ja sabe o indice do seu par
      // (`pair`), entao nao ha busca binaria. O cache guarda so {chave, inicio, quantidade} (16 bytes) e os pontos ficam
      // em um vetor plano: ordenar entradas de 16 bytes custa uma fracao de ordenar o manifold inteiro (~270 bytes).
      nextWarmCache_.clear();
      nextWarmPts_.clear();
      for (const auto& c : contacts_) {
        curPairs_[c.pair].info.impulse += c.jn;
        if (enableWarmStarting && c.jn > 1e-6f) {
          const uint64_t k = Key(c.a, c.b);
          if (nextWarmCache_.empty() || nextWarmCache_.back().key != k) {
            nextWarmCache_.push_back({k, static_cast<uint32_t>(nextWarmPts_.size()), 0});
          }
          auto& we = nextWarmCache_.back();
          if (we.count < 8) { nextWarmPts_.push_back({c.p, c.n, c.jn, c.jt1, c.jt2}); ++we.count; }
        }
      }
      std::sort(nextWarmCache_.begin(), nextWarmCache_.end(), [](const WarmEntry& x, const WarmEntry& y) { return x.key < y.key; });
      warmCache_.swap(nextWarmCache_);
      warmPts_.swap(nextWarmPts_);
    } else {
      warmCache_.clear();
      warmPts_.clear();
    }

    // Ordena os pares por chave (precisa estar ordenado para o merge de eventos); o impulso ja foi acumulado acima.
    std::sort(curPairs_.begin(), curPairs_.end(), [](const PairEntry& x, const PairEntry& y) { return x.key < y.key; });

    lap(stats.solverMs);

    // 6) CCD (apenas corpos ativos que pediram CCD). Paralelo: cada corpo le so a BVH e o cache de formas (somente
    // leitura neste ponto) e escreve so a propria posicao, entao o resultado nao depende da ordem.
    JobSystem::Get().ParallelFor(activeCount, 512, [&](size_t b, size_t e) {
      for (size_t idx = b; idx < e; ++idx) {
        const Entity i = activeIndices_[idx];
        Rigidbody& r = rb[i];
        if (!r.useCCD || !r.IsDynamic() || r.isSleeping) continue;
        const float speed = r.velocity.Magnitude();
        const float reach = speed * dt;
        const float size = cache_[i].sphere ? cache_[i].r : std::min({cache_[i].e.x, cache_[i].e.y, cache_[i].e.z});
        if (reach <= size) continue;
        const RaycastHit h = Raycast(cache_[i].c, r.velocity, reach + size, i);
        if (h.hit && !col[h.entity].isTrigger) {
          const float allow = std::max(0.f, h.distance - size);
          tf[i].position += Normalized(r.velocity) * std::min(allow, reach) - r.velocity * dt;
        }
      }
    });

    lap(stats.ccdMs);

    // 7) Posicoes e rotacoes (paralelo, apenas corpos ativos)
    JobSystem::Get().ParallelFor(activeCount, 512, [&](size_t b, size_t e) {
      for (size_t idx = b; idx < e; ++idx) {
        const Entity i = activeIndices_[idx];
        Rigidbody& r = rb[i];
        if (r.IsStatic() || (r.isSleeping && !r.isKinematic)) continue;
        tf[i].position += r.velocity * dt;
        const Vec3 w = r.angularVelocity;
        if (w.SqrMagnitude() > 1e-12f) {
          const Quat dq{w.x * dt * 0.5f, w.y * dt * 0.5f, w.z * dt * 0.5f, 0.f};
          Quat q = dq * tf[i].rotation;
          tf[i].rotation = Quat{tf[i].rotation.x + q.x, tf[i].rotation.y + q.y, tf[i].rotation.z + q.z, tf[i].rotation.w + q.w}.Normalized();
        }
      }
    });

    // 8) Sono + Ilhas de Simulacao (O(ativos + pares) via stamp)
    if (!enableIslands || n == 0) {
      for (size_t idx = 0; idx < activeCount; ++idx) {
        const Entity i = activeIndices_[idx];
        Rigidbody& r = rb[i];
        if (!r.IsDynamic() || r.isSleeping) { if (!r.isSleeping) ++stats.awake; continue; }
        if (r.velocity.Magnitude() < r.sleepThreshold && r.angularVelocity.Magnitude() < r.sleepThreshold) {
          r.sleepTimer += dt;
          if (r.sleepTimer > 0.5f) { r.isSleeping = true; r.velocity = r.angularVelocity = {}; }
        } else {
          r.sleepTimer = 0.f;
        }
        if (!r.isSleeping) ++stats.awake;
      }
    } else {
      UpdateIslandsAndSleep(rb, n, dt);
    }

    // Passo adaptativo: conta passos seguidos com todos os corpos ativos lentos (limite de ENTRADA, sem histerese extra).
    if (enableAdaptiveStep) {
      std::atomic<bool> fast{false};
      const float lin2 = slowSpeed * slowSpeed, ang2 = slowAngular * slowAngular;
      JobSystem::Get().ParallelFor(activeCount, 2048, [&](size_t b, size_t e) {
        if (fast.load(std::memory_order_relaxed)) return;
        for (size_t k = b; k < e; ++k) {
          const Rigidbody& r = rb[activeIndices_[k]];
          if (r.velocity.SqrMagnitude() > lin2 || r.angularVelocity.SqrMagnitude() > ang2) { fast.store(true, std::memory_order_relaxed); return; }
        }
      });
      slowHold_ = (fast.load() || kinematicCount_ > 0) ? 0 : std::min(slowHold_ + 1, 1 << 20);
    }

    // 9) Eventos Enter/Stay/Exit por two-pointer merge O(P)
    {
      size_t i = 0, j = 0;
      while (i < curPairs_.size() && j < prevPairs_.size()) {
        if (curPairs_[i].key < prevPairs_[j].key) {
          const auto& p = curPairs_[i++].info;
          events_.push_back({p.a, p.b, p.p, p.n, p.impulse, CollisionType::Enter, p.trigger});
        } else if (prevPairs_[j].key < curPairs_[i].key) {
          const auto& p = prevPairs_[j++].info;
          events_.push_back({p.a, p.b, {}, {}, 0.f, CollisionType::Exit, p.trigger});
        } else {
          const auto& p = curPairs_[i++].info;
          ++j;
          if (emitStayEvents) events_.push_back({p.a, p.b, p.p, p.n, p.impulse, CollisionType::Stay, p.trigger});
        }
      }
      while (i < curPairs_.size()) {
        const auto& p = curPairs_[i++].info;
        events_.push_back({p.a, p.b, p.p, p.n, p.impulse, CollisionType::Enter, p.trigger});
      }
      while (j < prevPairs_.size()) {
        const auto& p = prevPairs_[j++].info;
        events_.push_back({p.a, p.b, {}, {}, 0.f, CollisionType::Exit, p.trigger});
      }
    }
    prevPairs_.swap(curPairs_);
    TrimEvents();
    lap(stats.finishMs);
  }

  static float c0Up(const Vec3& n) { return n.y; }
  static uint64_t Key(Entity a, Entity b) { if (a > b) std::swap(a, b); return (static_cast<uint64_t>(a) << 32) | b; }
  const PhysicsMaterial& Mat(uint16_t id) const { return materials[id < materials.size() ? id : 0]; }
  void TrimEvents() {
    if (events_.size() > 20000) events_.erase(events_.begin(), events_.begin() + 10000);
  }

  static Mat3 InvInertiaWorld(const Rigidbody& r, const Mat3& R) {
    Mat3 out; if (!r.IsDynamic()) { out.r[0] = out.r[1] = out.r[2] = {}; return out; }
    const float d[3] = {r.inverseInertiaLocal.x, r.inverseInertiaLocal.y, r.inverseInertiaLocal.z};
    float m[3][3];
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) { float s = 0; for (int k = 0; k < 3; ++k) s += At(R.r[i], k) * d[k] * At(R.r[j], k); m[i][j] = s; }
    for (int i = 0; i < 3; ++i) out.r[i] = {m[i][0], m[i][1], m[i][2]};
    return out;
  }

  // ------------------------------------------------------------------ narrow-phase
  // Vista convexa de uma forma nao esfera (casco, cilindro ou caixa) para o SAT convexo.
  static void ViewOf(const Shape& s, ConvexView& v) {
    if (s.hull) BuildConvexView(*s.hull, s.R, s.c, Vec3{s.hs[0], s.hs[1], s.hs[2]}, v);
    else if (s.cyl) BuildCylinderView(s.R, s.c, s.r, s.hh, v);
    else BuildBoxView(s.R, s.c, s.e, v);
  }

  // Casco x (casco | caixa | esfera). Usa o mesmo formato Pt (ponto, normal A->B, profundidade) das caixas.
  static bool CollideHull(const Shape& A, const Shape& B, std::vector<Pt>& out) {
    if (A.sphere || B.sphere) {
      const Shape& S = A.sphere ? A : B; const Shape& X = A.sphere ? B : A;
      ConvexView xv; ViewOf(X, xv);
      ConvexContact cc;
      if (!SphereConvexCollide(S.c, S.r, xv, cc)) return false;   // normal da esfera para X
      out.push_back({cc.p, A.sphere ? cc.n : -cc.n, cc.depth});
      return true;
    }
    ConvexView av, bv; ViewOf(A, av); ViewOf(B, bv);
    ConvexContact cc[kConvexMaxContacts];
    const int n = ConvexCollide(av, bv, cc);
    for (int i = 0; i < n; ++i) out.push_back({cc[i].p, cc[i].n, cc[i].depth});
    return n > 0;
  }

  bool Collide(const Shape& A, const Shape& B, std::vector<Pt>& out) const {
    // Casco e cilindro (prisma de 16 lados) usam o SAT convexo; a esfera so e tratada como esfera exata nele.
    if (A.hull || B.hull || A.cyl || B.cyl) return CollideHull(A, B, out);
    if (A.sphere && B.sphere) return SphereSphere(A, B, out);
    if (A.sphere) return SphereBox(A, B, out);
    if (B.sphere) {
      const size_t first = out.size();
      if (!SphereBox(B, A, out)) return false;
      for (size_t i = first; i < out.size(); ++i) out[i].n = -out[i].n;
      return true;
    }
    return BoxBox(A, B, out);
  }

  static bool SphereSphere(const Shape& A, const Shape& B, std::vector<Pt>& out) {
    const Vec3 d = B.c - A.c; const float dist = d.Magnitude(), rr = A.r + B.r;
    if (dist >= rr) return false;
    const Vec3 n = dist > 1e-6f ? d * (1.f / dist) : Vec3{0, 1, 0};
    out.push_back({A.c + n * (A.r - (rr - dist) * 0.5f), n, rr - dist}); return true;
  }

  static bool SphereBox(const Shape& S, const Shape& X, std::vector<Pt>& out) {
    const Vec3 rel = S.c - X.c; const Vec3 p = X.R.Transposed() * rel;
    Vec3 q{std::clamp(p.x, -X.e.x, X.e.x), std::clamp(p.y, -X.e.y, X.e.y), std::clamp(p.z, -X.e.z, X.e.z)};
    Vec3 nLocal; float depth;
    const Vec3 d = p - q; const float dist = d.Magnitude();
    if (dist > 1e-6f) { if (dist >= S.r) return false; nLocal = d * (1.f / dist); depth = S.r - dist; }
    else {
      const float dx = X.e.x - std::fabs(p.x), dy = X.e.y - std::fabs(p.y), dz = X.e.z - std::fabs(p.z);
      if (dx <= dy && dx <= dz) { nLocal = {p.x >= 0 ? 1.f : -1.f, 0, 0}; q.x = nLocal.x * X.e.x; depth = S.r + dx; }
      else if (dy <= dz) { nLocal = {0, p.y >= 0 ? 1.f : -1.f, 0}; q.y = nLocal.y * X.e.y; depth = S.r + dy; }
      else { nLocal = {0, 0, p.z >= 0 ? 1.f : -1.f}; q.z = nLocal.z * X.e.z; depth = S.r + dz; }
    }
    const Vec3 nBoxToSphere = X.R * nLocal;
    out.push_back({X.c + X.R * q, -nBoxToSphere, depth});
    return true;
  }

  static bool BoxBox(const Shape& A, const Shape& B, std::vector<Pt>& out) {
    const Vec3 Aax[3] = {A.R.Col(0), A.R.Col(1), A.R.Col(2)}, Bax[3] = {B.R.Col(0), B.R.Col(1), B.R.Col(2)};
    const float ae[3] = {A.e.x, A.e.y, A.e.z}, be[3] = {B.e.x, B.e.y, B.e.z};
    const Vec3 T = B.c - A.c;
    float best = 1e30f; Vec3 bn; int kind = 0, ia = 0, ib = 0;
    auto test = [&](Vec3 L, bool edge, int i, int j) {
      const float len = L.Magnitude(); if (len < 1e-6f) return true; L = L * (1.f / len);
      float ra = 0, rb = 0; for (int k = 0; k < 3; ++k) { ra += ae[k] * std::fabs(Dot(Aax[k], L)); rb += be[k] * std::fabs(Dot(Bax[k], L)); }
      const float dist = std::fabs(Dot(T, L)), ov = ra + rb - dist;
      if (ov < 0.f) return false;
      const float score = edge ? ov * 1.05f + 1e-4f : ov;
      if (score < best) { best = score; bn = Dot(T, L) >= 0.f ? L : -L; kind = edge ? 1 : 0; ia = i; ib = j; }
      return true;
    };
    for (int i = 0; i < 3; ++i) if (!test(Aax[i], false, i, 0)) return false;
    for (int i = 0; i < 3; ++i) if (!test(Bax[i], false, 0, i)) return false;
    for (int i = 0; i < 3; ++i) for (int j = 0; j < 3; ++j) if (!test(Cross(Aax[i], Bax[j]), true, i, j)) return false;
    float raN = 0, rbN = 0; for (int k = 0; k < 3; ++k) { raN += ae[k] * std::fabs(Dot(Aax[k], bn)); rbN += be[k] * std::fabs(Dot(Bax[k], bn)); }
    const size_t first = out.size();
    auto inside = [&](const Shape& S, const Vec3& pt) { const Vec3 l = S.R.Transposed() * (pt - S.c); return std::fabs(l.x) <= S.e.x + 1e-3f && std::fabs(l.y) <= S.e.y + 1e-3f && std::fabs(l.z) <= S.e.z + 1e-3f; };
    for (int s = 0; s < 8; ++s) {
      const Vec3 v = B.c + Bax[0] * ((s & 1) ? be[0] : -be[0]) + Bax[1] * ((s & 2) ? be[1] : -be[1]) + Bax[2] * ((s & 4) ? be[2] : -be[2]);
      if (!inside(A, v)) continue;
      const float d = raN - Dot(v - A.c, bn); if (d > 0.f) out.push_back({v, bn, d});
    }
    for (int s = 0; s < 8; ++s) {
      const Vec3 v = A.c + Aax[0] * ((s & 1) ? ae[0] : -ae[0]) + Aax[1] * ((s & 2) ? ae[1] : -ae[1]) + Aax[2] * ((s & 4) ? ae[2] : -ae[2]);
      if (!inside(B, v)) continue;
      const float d = Dot(v - B.c, bn) + rbN; if (d > 0.f) out.push_back({v, bn, d});
    }
    if (out.size() == first) {
      Vec3 pa = A.c, pb = B.c;
      for (int k = 0; k < 3; ++k) { if (kind == 1 && k == ia) continue; pa += Aax[k] * (Dot(Aax[k], bn) > 0 ? ae[k] : -ae[k]); }
      for (int k = 0; k < 3; ++k) { if (kind == 1 && k == ib) continue; pb += Bax[k] * (Dot(Bax[k], bn) > 0 ? -be[k] : be[k]); }
      Vec3 mid = (pa + pb) * 0.5f;
      if (kind == 1) {
        const Vec3 d1 = Aax[ia], d2 = Bax[ib], r = pa - pb;
        const float a = Dot(d1, d1), e2 = Dot(d2, d2), b2 = Dot(d1, d2), c = Dot(d1, r), f = Dot(d2, r), den = a * e2 - b2 * b2;
        if (std::fabs(den) > 1e-8f) { const float s = (b2 * f - c * e2) / den, t = (a * f - b2 * c) / den; mid = ((pa + d1 * s) + (pb + d2 * t)) * 0.5f; }
      }
      out.push_back({mid, bn, std::max(best, 1e-4f)});
    }
    if (out.size() - first > kMaxManifoldPoints) {
      // Fica so com os kMaxManifoldPoints mais profundos (stable_sort: empates mantem a ordem -> deterministico).
      std::stable_sort(out.begin() + static_cast<long>(first), out.end(), [](const Pt& x, const Pt& y) { return x.depth > y.depth; });
      out.resize(first + kMaxManifoldPoints);
    }
    return true;
  }

  // Teste de UM corpo da BVH: aplica o filtro (entidade, camada, gatilho) e depois o teste exato da forma.
  bool RayBody(Entity e, const Vec3& o, const Vec3& d, float maxT, const RaycastFilter& f, float& tOut, Vec3& nOut) const {
    if (e >= cache_.size() || e == f.ignore) return false;
    const Shape& S = cache_[e];
    if (((f.layerMask >> (S.layer & 31u)) & 1u) == 0u) return false;                       // camada fora da mascara
    if (S.trigger && (f.triggers == QueryTriggerInteraction::Ignore ||
                      (f.triggers == QueryTriggerInteraction::UseGlobal && !queryTriggersByDefault))) return false;
    bool inside = false;
    if (!RayShape(S, o, d, maxT, tOut, nOut, &inside)) return false;
    return !(f.ignoreBackface && inside);                                                   // raio nasceu dentro: "face de tras"
  }

  // Teste exato raio x forma. `startsInside` (opcional) = true quando o raio nasce dentro da forma (acerto em t = 0 ou
  // saindo pela face de tras). Normal sempre no mundo.
  static bool RayShape(const Shape& S, const Vec3& o, const Vec3& d, float maxT, float& tOut, Vec3& nOut, bool* startsInside = nullptr) {
    if (S.sphere) {
      const Vec3 oc = o - S.c; const float b = Dot(oc, d), c = Dot(oc, oc) - S.r * S.r, disc = b * b - c; if (disc < 0.f) return false;
      float t = -b - std::sqrt(disc); bool in = false; if (t < 0.f) { t = -b + std::sqrt(disc); in = true; if (t < 0.f) return false; }
      if (t > maxT) return false;
      tOut = t; nOut = Normalized(o + d * t - S.c); if (startsInside) *startsInside = in; return true;
    }
    if (S.hull) return RayConvex(*S.hull, S.R, S.c, Vec3{S.hs[0], S.hs[1], S.hs[2]}, o, d, maxT, tOut, nOut, startsInside);
    if (S.cyl) return RayCylinder(S.R, S.c, S.r, S.hh, o, d, maxT, tOut, nOut, startsInside);
    const Mat3 Rt = S.R.Transposed(); const Vec3 lo = Rt * (o - S.c), ld = Rt * d;
    float t0 = 0.f, t1 = maxT; int axis = -1; float sgn = 1.f;
    for (int i = 0; i < 3; ++i) {
      const float oi = At(lo, i), di = At(ld, i), ei = At(S.e, i);
      if (std::fabs(di) < 1e-9f) { if (std::fabs(oi) > ei) return false; continue; }
      float a = (-ei - oi) / di, b = (ei - oi) / di, s = -1.f; if (a > b) { std::swap(a, b); s = 1.f; }
      if (a > t0) { t0 = a; axis = i; sgn = s; } t1 = std::min(t1, b); if (t0 > t1) return false;
    }
    tOut = t0; Vec3 nl{}; if (axis == 0) nl.x = sgn; else if (axis == 1) nl.y = sgn; else if (axis == 2) nl.z = sgn; else nl = {0, 1, 0};
    nOut = S.R * nl; if (startsInside) *startsInside = axis < 0; return true;
  }

  // ------------------------------------------------------------------ solver paralelo
  void PreSolve(const std::vector<Transform>& tf, std::vector<Rigidbody>& rb, float dt) {
    JobSystem::Get().ParallelFor(contacts_.size(), 256, [&](size_t b, size_t e) {
      for (size_t i = b; i < e; ++i) {
        auto& c = contacts_[i];
        const Rigidbody& A = rb[c.a];
        const Rigidbody& B = rb[c.b];
        c.ra = c.p - tf[c.a].position;
        c.rb = c.p - tf[c.b].position;
        const Mat3& IA = invIw_[c.a];
        const Mat3& IB = invIw_[c.b];
        auto eff = [&](const Vec3& dir) {
          const Vec3 rna = Cross(c.ra, dir), rnb = Cross(c.rb, dir);
          return A.inverseMass + B.inverseMass + Dot(dir, Cross(IA * rna, c.ra) + Cross(IB * rnb, c.rb));
        };
        const float k = eff(c.n);
        c.normalMass = k > 1e-9f ? 1.f / k : 0.f;
        const Vec3 vrel = (B.velocity + Cross(B.angularVelocity, c.rb)) - (A.velocity + Cross(A.angularVelocity, c.ra));
        const float vn = Dot(vrel, c.n);
        const float pen = std::max(c.depth - slop, 0.f);
        if (enableSoftConstraints) {
          const float omega = 2.f * 3.14159265f * contactHertz;
          const float a1 = 2.f * contactDampingRatio + omega * dt;
          const float a2 = dt * omega * a1;
          c.normalMass *= a2 / (1.f + a2);
          c.impulseSoftScale = 1.f / (1.f + a2);
          c.bias = std::min(4.f, (omega / a1) * pen);
        } else {
          c.impulseSoftScale = 0.f;
          c.bias = std::min(4.f, baumgarte / dt * pen);
        }
        if (vn < -restitutionThreshold) c.bias += -c.e * vn;
        Vec3 t = vrel - c.n * vn;
        t = t.SqrMagnitude() > 1e-8f ? Normalized(t) : (std::fabs(c.n.x) > 0.9f ? Normalized(Cross(c.n, Vec3{0, 1, 0})) : Normalized(Cross(c.n, Vec3{1, 0, 0})));
        c.t1 = t;
        c.t2 = Normalized(Cross(c.n, t));
        const float k1 = eff(c.t1), k2 = eff(c.t2);
        c.tangentMass = k1 > 1e-9f ? 1.f / k1 : 0.f;
        c.tangentMass2 = k2 > 1e-9f ? 1.f / k2 : 0.f;
        c.jn = c.jt1 = c.jt2 = 0.f;
        if (enableWarmStarting && !warmCache_.empty()) {
          const uint64_t pairKey = Key(c.a, c.b);
          const auto it = std::lower_bound(warmCache_.begin(), warmCache_.end(), pairKey, [](const WarmEntry& e, uint64_t key) { return e.key < key; });
          if (it != warmCache_.end() && it->key == pairKey) {
            const WarmPoint* wp = warmPts_.data() + it->first;
            for (uint8_t m = 0; m < it->count; ++m) {
              if ((c.p - wp[m].p).SqrMagnitude() < 0.04f && Dot(c.n, wp[m].n) > 0.9f) {
                c.jn = wp[m].jn * warmStartFactor;
                c.jt1 = wp[m].jt1 * warmStartFactor;
                c.jt2 = wp[m].jt2 * warmStartFactor;
                break;
              }
            }
          }
        }
      }
    });
  }

  void ApplyWarmStart(std::vector<Rigidbody>& rb) {
    int warmCount = 0;
    for (const auto& c : contacts_) {
      if (c.jn <= 0.f && std::fabs(c.jt1) <= 0.f && std::fabs(c.jt2) <= 0.f) continue;
      ++warmCount;
      const Vec3 P = c.n * c.jn + c.t1 * c.jt1 + c.t2 * c.jt2;
      Rigidbody& A = rb[c.a];
      Rigidbody& B = rb[c.b];
      if (A.IsDynamic()) { A.velocity -= P * A.inverseMass; A.angularVelocity -= invIw_[c.a] * Cross(c.ra, P); }
      if (B.IsDynamic()) { B.velocity += P * B.inverseMass; B.angularVelocity += invIw_[c.b] * Cross(c.rb, P); }
    }
    stats.warmStartedContacts += warmCount;
  }

  void UpdateIslandsAndSleep(std::vector<Rigidbody>& rb, size_t n, float dt) {
    if (islandParent_.size() < n) {
      islandParent_.resize(n);
      islandRank_.resize(n, 0);
      islandAwake_.resize(n, 0);
      islandSeen_.resize(n, 0);
      islandStamp_.resize(n, 0);
    }
    auto ensureNode = [&](Entity x) {
      if (islandStamp_[x] != frameStamp_) {
        islandStamp_[x] = frameStamp_;
        islandParent_[x] = x;
        islandRank_[x] = 0;
        islandAwake_[x] = 0;
        islandSeen_[x] = 0;
      }
    };
    auto findRoot = [&](Entity x) {
      ensureNode(x);
      while (islandParent_[x] != x) {
        islandParent_[x] = islandParent_[islandParent_[x]];
        x = islandParent_[x];
      }
      return x;
    };
    auto unite = [&](Entity a, Entity b) {
      Entity ra = findRoot(a), rbRoot = findRoot(b);
      if (ra == rbRoot) return;
      if (islandRank_[ra] < islandRank_[rbRoot]) std::swap(ra, rbRoot);
      islandParent_[rbRoot] = ra;
      if (islandRank_[ra] == islandRank_[rbRoot]) ++islandRank_[ra];
    };

    for (const auto& kv : curPairs_) {
      if (kv.info.trigger) continue;
      const Entity a = kv.info.a, b = kv.info.b;
      if (rb[a].IsDynamic() && rb[b].IsDynamic()) unite(a, b);
    }

    // Passada 1 (PARALELA): atualiza o cronometro de sono de cada corpo e decide se ele, sozinho, mantem a ilha acordada.
    // Cada iteracao escreve so no proprio corpo; a uniao das ilhas (union-find, serial) ja terminou acima.
    const size_t activeCount = activeIndices_.size();
    islandKeep_.resize(activeCount);
    JobSystem::Get().ParallelFor(activeCount, 1024, [&](size_t b, size_t e) {
      for (size_t k = b; k < e; ++k) {
        Rigidbody& r = rb[activeIndices_[k]];
        uint8_t keep = 0;
        if (r.IsDynamic() && !r.isSleeping) {
          if (r.velocity.Magnitude() < r.sleepThreshold && r.angularVelocity.Magnitude() < r.sleepThreshold) {
            r.sleepTimer += dt;
            keep = r.sleepTimer <= 0.5f ? 1 : 0;
          } else {
            r.sleepTimer = 0.f;
            keep = 1;
          }
        }
        islandKeep_[k] = keep;
      }
    });
    // Passada 2 (serial, union-find com compressao de caminho): marca as ilhas acordadas e conta as ilhas.
    int islandCount = 0;
    for (size_t k = 0; k < activeCount; ++k) {
      const Entity i = activeIndices_[k];
      if (!rb[i].IsDynamic()) continue;
      const Entity root = findRoot(i);
      if (islandKeep_[k]) islandAwake_[root] = 1;
      if (!islandSeen_[root]) { islandSeen_[root] = 1; ++islandCount; }
    }
    // Passada 3 (PARALELA): aplica o estado. A busca da raiz e so de leitura (sem compressao), seguro em paralelo porque
    // nenhuma escrita em islandParent_ acontece aqui.
    std::atomic<int> awakeTotal{0};
    JobSystem::Get().ParallelFor(activeCount, 1024, [&](size_t b, size_t e) {
      int awake = 0;
      for (size_t k = b; k < e; ++k) {
        const Entity i = activeIndices_[k];
        Rigidbody& r = rb[i];
        if (!r.IsDynamic()) continue;
        Entity root = i;
        while (islandParent_[root] != root) root = islandParent_[root];
        if (islandAwake_[root]) { r.isSleeping = false; ++awake; }
        else { r.isSleeping = true; r.velocity = r.angularVelocity = {}; }
      }
      awakeTotal.fetch_add(awake, std::memory_order_relaxed);
    });
    stats.awake += awakeTotal.load();
    stats.islands = islandCount;
  }

  void SolveSingleContact(Contact& c, std::vector<Rigidbody>& rb) {
    Rigidbody& A = rb[c.a];
    Rigidbody& B = rb[c.b];
    auto vrel = [&] { return (B.velocity + Cross(B.angularVelocity, c.rb)) - (A.velocity + Cross(A.angularVelocity, c.ra)); };
    // So escreve em corpos dinamicos: estaticos/cinematicos nao sao escritos, evitando corrida de dados entre threads.
    const bool dynA = A.IsDynamic(), dynB = B.IsDynamic();
    auto apply = [&](const Vec3& P) {
      if (dynA) { A.velocity -= P * A.inverseMass; A.angularVelocity -= invIw_[c.a] * Cross(c.ra, P); }
      if (dynB) { B.velocity += P * B.inverseMass; B.angularVelocity += invIw_[c.b] * Cross(c.rb, P); }
    };
    {
      const float vn = Dot(vrel(), c.n);
      float dj = c.normalMass * (-vn + c.bias) - c.impulseSoftScale * c.jn;
      const float old = c.jn;
      c.jn = std::max(0.f, old + dj);
      dj = c.jn - old;
      apply(c.n * dj);
    }
    const float maxF = c.mu * c.jn;
    {
      const float vt = Dot(vrel(), c.t1);
      float dj = -c.tangentMass * vt;
      const float old = c.jt1;
      c.jt1 = std::clamp(old + dj, -maxF, maxF);
      dj = c.jt1 - old;
      apply(c.t1 * dj);
    }
    {
      const float vt = Dot(vrel(), c.t2);
      float dj = -c.tangentMass2 * vt;
      const float old = c.jt2;
      c.jt2 = std::clamp(old + dj, -maxF, maxF);
      dj = c.jt2 - old;
      apply(c.t2 * dj);
    }
  }

#ifdef NEWTOON_SIMD_SSE2
  // Wide-SIMD: resolve 4 contatos independentes da mesma cor simultaneamente nos registradores SSE2.
  void Solve4ContactsWide(uint32_t i0, uint32_t i1, uint32_t i2, uint32_t i3, std::vector<Rigidbody>& rb) {
    Contact* cs[4] = {&contacts_[i0], &contacts_[i1], &contacts_[i2], &contacts_[i3]};
    auto computeVn = [&](const Vec3& dir0, const Vec3& dir1, const Vec3& dir2, const Vec3& dir3) {
      const Vec3* dirs[4] = {&dir0, &dir1, &dir2, &dir3};
      float v[4];
      for (int lane = 0; lane < 4; ++lane) {
        const Contact& c = *cs[lane];
        const Rigidbody& A = rb[c.a];
        const Rigidbody& B = rb[c.b];
        const Vec3 vrel = (B.velocity + Cross(B.angularVelocity, c.rb)) - (A.velocity + Cross(A.angularVelocity, c.ra));
        v[lane] = Dot(vrel, *dirs[lane]);
      }
      return _mm_loadu_ps(v);
    };
    auto apply4 = [&](const Vec3& p0, const Vec3& p1, const Vec3& p2, const Vec3& p3) {
      const Vec3* ps[4] = {&p0, &p1, &p2, &p3};
      for (int lane = 0; lane < 4; ++lane) {
        const Contact& c = *cs[lane];
        const Vec3& P = *ps[lane];
        Rigidbody& A = rb[c.a];
        Rigidbody& B = rb[c.b];
        if (A.IsDynamic()) { A.velocity -= P * A.inverseMass; A.angularVelocity -= invIw_[c.a] * Cross(c.ra, P); }
        if (B.IsDynamic()) { B.velocity += P * B.inverseMass; B.angularVelocity += invIw_[c.b] * Cross(c.rb, P); }
      }
    };

    const __m128 zero = _mm_setzero_ps();
    // 1) Normal impulse (4 contatos em paralelo em SSE2)
    {
      const __m128 vn = computeVn(cs[0]->n, cs[1]->n, cs[2]->n, cs[3]->n);
      const __m128 nm = _mm_set_ps(cs[3]->normalMass, cs[2]->normalMass, cs[1]->normalMass, cs[0]->normalMass);
      const __m128 bias = _mm_set_ps(cs[3]->bias, cs[2]->bias, cs[1]->bias, cs[0]->bias);
      const __m128 soft = _mm_set_ps(cs[3]->impulseSoftScale, cs[2]->impulseSoftScale, cs[1]->impulseSoftScale, cs[0]->impulseSoftScale);
      const __m128 oldJn = _mm_set_ps(cs[3]->jn, cs[2]->jn, cs[1]->jn, cs[0]->jn);
      const __m128 dj = _mm_sub_ps(_mm_mul_ps(nm, _mm_sub_ps(bias, vn)), _mm_mul_ps(soft, oldJn));
      const __m128 newJn = _mm_max_ps(zero, _mm_add_ps(oldJn, dj));
      const __m128 delta = _mm_sub_ps(newJn, oldJn);
      alignas(16) float jnArr[4], dArr[4];
      _mm_store_ps(jnArr, newJn);
      _mm_store_ps(dArr, delta);
      for (int lane = 0; lane < 4; ++lane) cs[lane]->jn = jnArr[lane];
      apply4(cs[0]->n * dArr[0], cs[1]->n * dArr[1], cs[2]->n * dArr[2], cs[3]->n * dArr[3]);
    }

    const __m128 maxF = _mm_set_ps(cs[3]->mu * cs[3]->jn, cs[2]->mu * cs[2]->jn, cs[1]->mu * cs[1]->jn, cs[0]->mu * cs[0]->jn);
    const __m128 minF = _mm_sub_ps(zero, maxF);

    // 2) Tangente 1 (4 contatos em paralelo)
    {
      const __m128 vt = computeVn(cs[0]->t1, cs[1]->t1, cs[2]->t1, cs[3]->t1);
      const __m128 tm = _mm_set_ps(cs[3]->tangentMass, cs[2]->tangentMass, cs[1]->tangentMass, cs[0]->tangentMass);
      const __m128 oldJt = _mm_set_ps(cs[3]->jt1, cs[2]->jt1, cs[1]->jt1, cs[0]->jt1);
      const __m128 dj = _mm_sub_ps(zero, _mm_mul_ps(tm, vt));
      const __m128 newJt = _mm_min_ps(maxF, _mm_max_ps(minF, _mm_add_ps(oldJt, dj)));
      const __m128 delta = _mm_sub_ps(newJt, oldJt);
      alignas(16) float jtArr[4], dArr[4];
      _mm_store_ps(jtArr, newJt);
      _mm_store_ps(dArr, delta);
      for (int lane = 0; lane < 4; ++lane) cs[lane]->jt1 = jtArr[lane];
      apply4(cs[0]->t1 * dArr[0], cs[1]->t1 * dArr[1], cs[2]->t1 * dArr[2], cs[3]->t1 * dArr[3]);
    }

    // 3) Tangente 2 (4 contatos em paralelo)
    {
      const __m128 vt = computeVn(cs[0]->t2, cs[1]->t2, cs[2]->t2, cs[3]->t2);
      const __m128 tm = _mm_set_ps(cs[3]->tangentMass2, cs[2]->tangentMass2, cs[1]->tangentMass2, cs[0]->tangentMass2);
      const __m128 oldJt = _mm_set_ps(cs[3]->jt2, cs[2]->jt2, cs[1]->jt2, cs[0]->jt2);
      const __m128 dj = _mm_sub_ps(zero, _mm_mul_ps(tm, vt));
      const __m128 newJt = _mm_min_ps(maxF, _mm_max_ps(minF, _mm_add_ps(oldJt, dj)));
      const __m128 delta = _mm_sub_ps(newJt, oldJt);
      alignas(16) float jtArr[4], dArr[4];
      _mm_store_ps(jtArr, newJt);
      _mm_store_ps(dArr, delta);
      for (int lane = 0; lane < 4; ++lane) cs[lane]->jt2 = jtArr[lane];
      apply4(cs[0]->t2 * dArr[0], cs[1]->t2 * dArr[1], cs[2]->t2 * dArr[2], cs[3]->t2 * dArr[3]);
    }
  }
#endif

  // Resolve todas as cores independentes em paralelo (com Wide-SIMD 4x); apenas o ultimo balde (fallback) roda sequencialmente.
  void SolveContactsColored(std::vector<Rigidbody>& rb) {
    for (uint32_t colIdx = 0; colIdx < ConstraintColorGraph::kMaxColors - 1; ++colIdx) {
      const auto& bucket = colorGraph_.buckets[colIdx];
      if (bucket.empty()) continue;
      JobSystem::Get().ParallelFor(bucket.size(), 64, [&](size_t b, size_t e) {
        size_t i = b;
#ifdef NEWTOON_SIMD_SSE2
        for (; i + 4 <= e; i += 4) {
          Solve4ContactsWide(bucket[i], bucket[i + 1], bucket[i + 2], bucket[i + 3], rb);
        }
#endif
        for (; i < e; ++i) {
          SolveSingleContact(contacts_[bucket[i]], rb);
        }
      });
    }
    // Fallback sequencial caso algum contato tenha excedido as 15 cores paralelas
    for (uint32_t contactIdx : colorGraph_.buckets[ConstraintColorGraph::kMaxColors - 1]) {
      SolveSingleContact(contacts_[contactIdx], rb);
    }
  }

  struct NarrowResult {
    Pt pts[8];
    uint8_t count = 0;
    uint8_t trig = 0;   // 1 = par com gatilho (sem contatos de solver)
  };

  struct PairEntry {
    uint64_t key = 0;
    PairInfo info;
  };

  struct WarmPoint {
    Vec3 p, n;
    float jn = 0.f, jt1 = 0.f, jt2 = 0.f;
  };
  // Entrada do cache de warm start: aponta para `count` WarmPoint (ate 8) em warmPts_, a partir de `first`.
  struct WarmEntry {
    uint64_t key = 0;
    uint32_t first = 0;
    uint8_t count = 0;
  };

  ConstraintColorGraph colorGraph_;
  std::vector<Entity> activeIndices_, prepList_, prepChanged_;
  std::vector<std::vector<Entity>> chunkActive_, chunkPrep_, chunkChanged_;
  std::vector<uint8_t> lodBody_, wasActive_;   // corpo tem LODs de casco / estava ativo no passo anterior
  uint32_t stepCounter_ = 0;
  int stepScale_ = 1;            // 1 = passo normal; 2 = passo adaptativo (2x fixedDt)
  int slowHold_ = 0;             // passos seguidos em que todos os corpos ativos estavam lentos
  size_t kinematicCount_ = 0;    // cinematicos na ultima varredura (o passo adaptativo so vale sem eles)
  std::vector<Mat3> invIw_;
  std::vector<uint32_t> invIwStamp_, islandStamp_;
  uint32_t frameStamp_ = 0;
  std::vector<Shape> cache_;
  std::vector<AABB> boxes_;
  std::vector<char> valid_;
  BVH4 bvh_;
  size_t bvhBodyCount_ = 0, refitSteps_ = 0, movedSinceBuild_ = 0;
  std::vector<std::vector<std::pair<Entity, Entity>>> chunkPairs_;
  std::vector<std::pair<Entity, Entity>> pairs_;
  std::vector<NarrowResult> narrowResults_;
  std::vector<Contact> contacts_;
  std::vector<PairEntry> curPairs_, prevPairs_;
  std::vector<WarmEntry> warmCache_, nextWarmCache_;
  std::vector<WarmPoint> warmPts_, nextWarmPts_;
  std::vector<size_t> consPairs_, consContacts_;   // deslocamentos por bloco da consolidacao paralela
  std::vector<Entity> invIwList_;                  // corpos distintos que precisam da inercia no mundo neste passo
  std::vector<Entity> islandParent_;
  std::vector<uint8_t> islandRank_, islandAwake_, islandSeen_, islandKeep_;
  std::vector<Transform> prevTransforms_;
  std::vector<CollisionEvent> events_;
  float acc_ = 0.f;
  Vec3 collisionFocus_{0.f, 0.f, 0.f};   // ponto de foco do LOD de colisao (camera/jogador)
  bool hasCollisionFocus_ = false;       // false = LOD desligado
};

} // namespace Newtoon