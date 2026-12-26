// Newtoon Physics - PhysicsWorld: juntas (cadastro, grupos ligados, preparo e iteracao do solver).
// Incluido por newtoon_world.hpp; nao inclua direto.
#pragma once
#include "newtoon_world.hpp"

namespace Newtoon {

// ------------------------------------------------------------------ cadastro
inline JointId PhysicsWorld::AddJoint(const Joint& joint) {
  JointSlot slot;
  if (!AcceptJoint(joint, slot.joint)) return kNoJoint;
  const JointId id = joints_.Add(slot);
  if (id == kNoJoint) lastError_ = "PhysicsWorld::AddJoint: limite de juntas atingido";
  else TouchJoint(joint);
  return id;
}

inline bool PhysicsWorld::SetJoint(JointId id, const Joint& joint) {
  JointSlot* slot = joints_.Get(id);
  if (!slot) {
    lastError_ = "PhysicsWorld::SetJoint: junta inexistente";
    return false;
  }
  const Joint before = slot->joint;
  if (!AcceptJoint(joint, slot->joint)) return false;
  TouchJoint(before);
  TouchJoint(joint);
  return true;
}

inline bool PhysicsWorld::RemoveJoint(JointId id) {
  if (const JointSlot* slot = joints_.Get(id)) TouchJoint(slot->joint);
  return joints_.Remove(id);
}

inline size_t PhysicsWorld::RemoveJointsOf(Entity body) {
  std::vector<JointId> gone;
  joints_.ForEach([&](JointId id, const JointSlot& s) {
    if (s.joint.bodyA == body || s.joint.bodyB == body) gone.push_back(id);
  });
  for (JointId id : gone) RemoveJoint(id);
  return gone.size();
}

inline void PhysicsWorld::ClearJoints() {
  joints_.ForEach([&](JointId, const JointSlot& s) { TouchJoint(s.joint); });
  joints_.Clear();
}

inline const Joint* PhysicsWorld::GetJoint(JointId id) const noexcept {
  const JointSlot* s = joints_.Get(id);
  return s ? &s->joint : nullptr;
}
inline JointState PhysicsWorld::GetJointState(JointId id) const noexcept {
  const JointSlot* s = joints_.Get(id);
  return s ? s->state : JointState{};
}

inline bool PhysicsWorld::AcceptJoint(const Joint& in, Joint& out) {
  if (const char* why = JointProblem(in)) {
    lastError_ = std::string("PhysicsWorld: ") + why;
    return false;
  }
  out = in;
  out.hingeAxis = Normalized(in.hingeAxis);
  out.referenceRotation = in.referenceRotation.Normalized();
  return true;
}

// Mudou uma junta: os corpos dela acordam no proximo passo e a lista de pares ignorados e refeita.
inline void PhysicsWorld::TouchJoint(const Joint& joint) {
  jointPairsDirty_ = true;
  jointWake_.push_back(joint.bodyA);
  jointWake_.push_back(joint.bodyB);
}

// ------------------------------------------------------------------ grupos de corpos ligados
inline bool PhysicsWorld::JointUsable(const StepIO& io, const JointSlot& s) noexcept {
  if (s.state.broken) return false;
  auto ok = [&](Entity e) { return e == kNoEntity || (e < io.n && io.col[e].enabled); };
  auto dynamic = [&](Entity e) { return e != kNoEntity && io.rb[e].IsDynamic(); };
  return ok(s.joint.bodyA) && ok(s.joint.bodyB) && (dynamic(s.joint.bodyA) || dynamic(s.joint.bodyB));
}

inline uint32_t PhysicsWorld::JointBodyIndex(Entity e) {
  if (jointBodyIndex_[e] == 0) {
    jointBodies_.push_back(e);
    jointBodyIndex_[e] = static_cast<uint32_t>(jointBodies_.size());
  }
  return jointBodyIndex_[e] - 1;
}

// Corpos dinamicos ligados por juntas formam um grupo: acordam juntos e usam o mesmo nivel de SimLod.
// Refeito a cada passo porque o jogo pode trocar massa, isKinematic e enabled sem avisar.
inline void PhysicsWorld::UpdateJointGroups(const StepIO& io) {
  for (Entity e : jointBodies_)
    if (e < jointBodyIndex_.size()) jointBodyIndex_[e] = 0;
  jointBodies_.clear();
  for (Entity e : jointWake_) WakeBody(io, e);
  jointWake_.clear();
  if (jointPairsDirty_) RebuildJointPairs();
  if (joints_.Empty()) return;

  if (jointBodyIndex_.size() < io.n) jointBodyIndex_.resize(io.n, 0);
  joints_.ForEach([&](JointId, const JointSlot& s) {
    if (!JointUsable(io, s)) return;
    if (s.joint.bodyA != kNoEntity) JointBodyIndex(s.joint.bodyA);
    if (s.joint.bodyB != kNoEntity) JointBodyIndex(s.joint.bodyB);
  });
  const size_t count = jointBodies_.size();
  jointSets_.Reset(count);
  jointGroupAwake_.assign(count, 0);
  jointGroupDist2_.assign(count, std::numeric_limits<float>::max());
  joints_.ForEach([&](JointId, const JointSlot& s) {
    const Entity a = s.joint.bodyA, b = s.joint.bodyB;
    if (!JointUsable(io, s) || a == kNoEntity || b == kNoEntity) return;
    if (io.rb[a].IsDynamic() && io.rb[b].IsDynamic()) jointSets_.Unite(jointBodyIndex_[a] - 1, jointBodyIndex_[b] - 1);
  });
  for (uint32_t i = 0; i < count; ++i) {
    const uint32_t root = jointSets_.Find(i);
    if (IsBodyActive(io, jointBodies_[i])) jointGroupAwake_[root] = 1;
    jointGroupDist2_[root] = std::min(jointGroupDist2_[root], (io.tf[jointBodies_[i]].position - simLod.focus).SqrMagnitude());
  }
  // Cinematico em movimento nao entra no grupo, mas acorda quem esta preso nele.
  joints_.ForEach([&](JointId, const JointSlot& s) {
    const Entity a = s.joint.bodyA, b = s.joint.bodyB;
    if (!JointUsable(io, s) || a == kNoEntity || b == kNoEntity) return;
    if (!io.rb[a].IsDynamic() && IsBodyActive(io, a)) jointGroupAwake_[jointSets_.Find(jointBodyIndex_[b] - 1)] = 1;
    if (!io.rb[b].IsDynamic() && IsBodyActive(io, b)) jointGroupAwake_[jointSets_.Find(jointBodyIndex_[a] - 1)] = 1;
  });
  for (uint32_t i = 0; i < count; ++i)
    if (jointGroupAwake_[jointSets_.Find(i)]) WakeBody(io, jointBodies_[i]);
}

inline void PhysicsWorld::WakeBody(const StepIO& io, Entity e) {
  if (e >= io.n || !io.rb[e].IsDynamic() || !io.rb[e].isSleeping) return;
  io.rb[e].WakeUp();
  NotifyBodyAwake(e);
}

inline void PhysicsWorld::RebuildJointPairs() {
  jointPairs_.clear();
  joints_.ForEach([&](JointId, const JointSlot& s) {
    const Joint& j = s.joint;
    if (!j.collideConnected && !s.state.broken && j.bodyA != kNoEntity && j.bodyB != kNoEntity)
      jointPairs_.push_back(Key(j.bodyA, j.bodyB));
  });
  std::sort(jointPairs_.begin(), jointPairs_.end());
  jointPairsDirty_ = false;
}

inline bool PhysicsWorld::JointBlocksPair(Entity a, Entity b) const noexcept {
  if (jointPairs_.empty() || a >= jointBodyIndex_.size() || jointBodyIndex_[a] == 0) return false;
  return std::binary_search(jointPairs_.begin(), jointPairs_.end(), Key(a, b));
}

// Distancia ao foco usada pelo SimLod: a do corpo mais proximo do grupo. Faixa Proxy vira Reduced, porque ela nao resolve juntas.
inline float PhysicsWorld::LodDistance2(const StepIO& io, Entity e) const noexcept {
  if (e >= jointBodyIndex_.size() || jointBodyIndex_[e] == 0) return (io.tf[e].position - simLod.focus).SqrMagnitude();
  const float d2 = jointGroupDist2_[jointSets_.Root(jointBodyIndex_[e] - 1)];
  return d2 <= simLod.proxyRadius * simLod.proxyRadius ? std::min(d2, simLod.reducedRadius * simLod.reducedRadius) : d2;
}

// ------------------------------------------------------------------ preparo do solver
// Juntas de corpos que andam neste passo.
inline void PhysicsWorld::CollectActiveJoints(const StepIO& io) {
  activeJoints_.clear();
  joints_.ForEach([&](JointId, JointSlot& s) {
    if (!JointUsable(io, s)) return;
    const Entity e = s.joint.bodyA != kNoEntity && io.rb[s.joint.bodyA].IsDynamic() ? s.joint.bodyA : s.joint.bodyB;
    if (io.rb[e].isSleeping || (simLod.enabled && LodStepsSkipped(LodDistance2(io, e), lodStep_))) return;
    JointSolve j;
    j.slot = &s;
    activeJoints_.push_back(j);
  });
  stats.joints += static_cast<int>(activeJoints_.size());
}

inline void PhysicsWorld::PreSolveJoints(const StepIO& io) {
  for (JointSolve& j : activeJoints_) PreSolveJoint(io, j);
}

inline const Transform& PhysicsWorld::JointPose(const StepIO& io, Entity e) noexcept {
  static const Transform kWorld;
  return e == kNoEntity ? kWorld : io.tf[e];
}

// Meio passo da curva que a ancora faz por girar com o corpo (termo centripeto). Sem ele cada passo sai pela
// tangente, a correcao de posicao puxa de volta e um pendulo perde metade da energia em poucos segundos.
// O divisor e o que Rotate() anda de fato num giro grande; sem ele a curva cresce com o quadrado do giro e se alimenta.
inline Vec3 PhysicsWorld::AnchorCurve(const StepIO& io, Entity e, const Vec3& arm, float dt) noexcept {
  if (e == kNoEntity || !(io.rb[e].IsDynamic() || io.rb[e].isKinematic)) return {};
  const Vec3& w = io.rb[e].angularVelocity;
  const float half = 0.5f * dt;
  return Cross(w, Cross(w, arm)) * (half / (1.f + w.SqrMagnitude() * half * half));
}

inline void PhysicsWorld::PreSolveJoint(const StepIO& io, JointSolve& s) {
  const Joint& j = s.slot->joint;
  const Transform &ta = JointPose(io, j.bodyA), &tb = JointPose(io, j.bodyB);
  const float dt = EffectiveDt(io, j.bodyA != kNoEntity && io.rb[j.bodyA].IsDynamic() ? j.bodyA : j.bodyB);
  LockGeometry(j, ta, tb, s.lock);
  s.curve = AnchorCurve(io, j.bodyB, s.lock.rb, dt) - AnchorCurve(io, j.bodyA, s.lock.ra, dt);
  if (j.hertz > 0.f) {
    const Softness soft = MakeSoft(j.hertz, j.dampingRatio, dt);
    s.biasRate = soft.biasRate;
    s.massScale = soft.massScale;
    s.impulseScale = soft.impulseScale;
  }
  BuildLockMatrix(s.lock, solverStorage_.inverseMass[s.sa] + solverStorage_.inverseMass[s.sb],
                  solverStorage_.inverseInertiaWorld[s.sa], solverStorage_.inverseInertiaWorld[s.sb]);
  if (j.type != JointType::Fixed) AddAngleRows(s, ta.rotation, tb.rotation, dt);
  const float* saved = s.slot->lockImpulse;
  if (enableWarmStarting) std::copy(saved, saved + s.lock.size, s.lock.impulse);
  else for (JointRow& r : s.rows) r.impulse = 0.f;
  ApplyLockImpulse(s, s.lock.impulse);
  for (uint8_t i = 0; i < s.rowCount; ++i) ApplyJointTorque(s, s.rows[i].axis * s.rows[i].impulse);
}

// Bracos, eixos travados e quanto cada linha esta fora do lugar nas poses dadas.
inline void PhysicsWorld::LockGeometry(const Joint& j, const Transform& ta, const Transform& tb, JointLock& l) noexcept {
  l.ra = ta.rotation.Rotate(j.anchorPointA);
  l.rb = tb.rotation.Rotate(j.anchorPointB);
  const Vec3 gap = (tb.position + l.rb) - (ta.position + l.ra);
  for (int i = 0; i < 3; ++i) l.error[i] = At(gap, i);
  l.size = 3;
  Vec3 turned;
  if (j.type == JointType::Fixed) {
    Quat d = tb.rotation * Conjugate(ta.rotation * j.referenceRotation);
    if (d.w < 0.f) d = {-d.x, -d.y, -d.z, -d.w};
    turned = {2.f * d.x, 2.f * d.y, 2.f * d.z};
    const Mat3 R = ta.rotation.ToMat3();
    for (int i = 0; i < 3; ++i) l.axis[i] = R.Col(i);
    l.size = 6;
  } else if (j.type == JointType::Hinge) {
    const Vec3 axis = ta.rotation.Rotate(j.hingeAxis);
    turned = Cross(axis, tb.rotation.Rotate(Conjugate(j.referenceRotation).Rotate(j.hingeAxis)));
    // Os dois eixos nascem no espaco de A: giram com ele e o impulso guardado continua valendo.
    const Vec3 side = Normalized(Cross(j.hingeAxis, std::fabs(j.hingeAxis.x) > 0.9f ? Vec3{0.f, 1.f, 0.f} : Vec3{1.f, 0.f, 0.f}));
    l.axis[0] = ta.rotation.Rotate(side);
    l.axis[1] = Cross(axis, l.axis[0]);
    l.size = 5;
  }
  for (int i = 3; i < l.size; ++i) l.error[i] = Dot(turned, l.axis[i - 3]);
}

// Massa efetiva da trava, ja invertida. Eixo que nenhum dos corpos pode girar fica com linha zero.
inline void PhysicsWorld::BuildLockMatrix(JointLock& l, float invMass, const SymMat3& IA, const SymMat3& IB) noexcept {
  const Vec3 unit[3] = {{1.f, 0.f, 0.f}, {0.f, 1.f, 0.f}, {0.f, 0.f, 1.f}};
  float k[6][6] = {};
  for (int c = 0; c < l.size; ++c) {
    const bool point = c < 3;
    const Vec3 wa = IA * (point ? Cross(l.ra, unit[c]) : l.axis[c - 3]), wb = IB * (point ? Cross(l.rb, unit[c]) : l.axis[c - 3]);
    const Vec3 v = Cross(wa, l.ra) + Cross(wb, l.rb) + (point ? unit[c] * invMass : Vec3{});
    for (int r = 0; r < 3; ++r) k[r][c] = At(v, r);
    for (int r = 3; r < l.size; ++r) k[r][c] = Dot(l.axis[r - 3], wa + wb);
  }
  InvertSymmetric(k, l.inv, l.size);
}

// Gauss-Jordan sem troca de linhas: serve porque a matriz e simetrica e positiva. Pivo nulo = direcao sem movimento.
inline void PhysicsWorld::InvertSymmetric(float (&k)[6][6], float (&inv)[6][6], int n) noexcept {
  for (int i = 0; i < n; ++i)
    for (int c = 0; c < n; ++c) inv[i][c] = i == c ? 1.f : 0.f;
  for (int p = 0; p < n; ++p) {
    const bool dead = k[p][p] < 1e-9f;
    const float d = dead ? 0.f : 1.f / k[p][p];
    for (int c = 0; c < n; ++c) {
      k[p][c] *= d;
      inv[p][c] *= d;
    }
    for (int r = 0; r < n; ++r) {
      const float f = r == p ? 0.f : k[r][p];
      if (f == 0.f) continue;
      for (int c = 0; c < n; ++c) {
        k[r][c] -= f * k[p][c];
        inv[r][c] -= f * inv[p][c];
      }
    }
  }
}

inline JointRow& PhysicsWorld::AddJointRow(JointSolve& s, uint8_t kind, const Vec3& axis, float lo, float hi) const {
  JointRow& r = s.rows[s.rowCount++];
  r = {};
  r.kind = kind;
  r.axis = axis;
  r.lo = lo;
  r.hi = hi;
  const float k = Dot(axis, solverStorage_.inverseInertiaWorld[s.sa] * axis) + Dot(axis, solverStorage_.inverseInertiaWorld[s.sb] * axis);
  r.mass = k > 1e-12f ? 1.f / k : 0.f;
  r.impulse = std::clamp(s.slot->rowImpulse[kind], lo, hi);
  return r;
}

// Impede `room` (quanto falta para o limite) de ficar negativo; `axis` e o sentido em que `room` cresce.
// Longe do limite so segura a velocidade que passaria dele neste passo; fora dele, traz de volta aos poucos.
inline void PhysicsWorld::AddLimitRow(JointSolve& s, uint8_t kind, const Vec3& axis, float room, float dt) const {
  JointRow& r = AddJointRow(s, kind, axis, 0.f, std::numeric_limits<float>::max());
  r.bias = (room > 0.f ? room : std::max(room * baumgarte, -0.05f)) / dt;
}

// Angulo de torcao de `qb` em relacao ao repouso, em torno do eixo dado no espaco de B.
inline float PhysicsWorld::TwistAngle(const Quat& rest, const Quat& qb, const Vec3& axisB) noexcept {
  Quat d = Conjugate(rest) * qb;
  if (d.w < 0.f) d = {-d.x, -d.y, -d.z, -d.w};
  return 2.f * std::atan2(d.x * axisB.x + d.y * axisB.y + d.z * axisB.z, d.w);
}

// Motor e limites da dobradica; torcao e cone da bola.
inline void PhysicsWorld::AddAngleRows(JointSolve& s, const Quat& qa, const Quat& qb, float dt) const {
  const Joint& j = s.slot->joint;
  const Vec3 axisLocalB = Conjugate(j.referenceRotation).Rotate(j.hingeAxis);
  const Vec3 axisA = qa.Rotate(j.hingeAxis), axisB = qb.Rotate(axisLocalB);
  const float angle = TwistAngle(qa * j.referenceRotation, qb, axisLocalB);
  s.slot->state.angle = angle;
  const bool ball = j.type == JointType::BallAndSocket;
  if (!ball && j.enableMotor) {
    const float top = j.maxMotorTorque * dt;
    AddJointRow(s, 0, axisA, -top, top).bias = -j.motorSpeed;
  }
  if (!j.enableLimit) return;
  if (ball) {
    const Vec3 bend = Cross(axisB, axisA);   // sentido que fecha o cone
    const float sine = bend.Magnitude();
    if (sine > 1e-4f) AddLimitRow(s, 3, bend * (1.f / sine), j.swingLimit - std::atan2(sine, Dot(axisA, axisB)), dt);
  }
  // So o limite mais proximo entra: os dois ao mesmo tempo nunca seguram nada a mais.
  const Vec3 axis = ball ? axisB : axisA;
  if (angle - j.lowerAngle < j.upperAngle - angle) AddLimitRow(s, 1, axis, angle - j.lowerAngle, dt);
  else AddLimitRow(s, 2, -axis, j.upperAngle - angle, dt);
}

// ------------------------------------------------------------------ iteracao
inline void PhysicsWorld::ApplyJointTorque(const JointSolve& s, const Vec3& l) noexcept {
  if (s.sa >= firstDynamicSlot_) solverStorage_.angularVelocity[s.sa] -= solverStorage_.inverseInertiaWorld[s.sa] * l;
  if (s.sb >= firstDynamicSlot_) solverStorage_.angularVelocity[s.sb] += solverStorage_.inverseInertiaWorld[s.sb] * l;
}

inline void PhysicsWorld::ApplyJointImpulse(const JointSolve& s, const Vec3& p) noexcept {
  if (s.sa >= firstDynamicSlot_) {
    solverStorage_.linearVelocity[s.sa] -= p * solverStorage_.inverseMass[s.sa];
    solverStorage_.angularVelocity[s.sa] -= solverStorage_.inverseInertiaWorld[s.sa] * Cross(s.lock.ra, p);
  }
  if (s.sb >= firstDynamicSlot_) {
    solverStorage_.linearVelocity[s.sb] += p * solverStorage_.inverseMass[s.sb];
    solverStorage_.angularVelocity[s.sb] += solverStorage_.inverseInertiaWorld[s.sb] * Cross(s.lock.rb, p);
  }
}

inline void PhysicsWorld::ApplyLockImpulse(const JointSolve& s, const float* p) noexcept {
  ApplyJointImpulse(s, {p[0], p[1], p[2]});
  Vec3 torque;
  for (int i = 3; i < s.lock.size; ++i) torque += s.lock.axis[i - 3] * p[i];
  if (s.lock.size > 3) ApplyJointTorque(s, torque);
}

// Limites e motor primeiro, trava por ultimo: e nela que um corpo solto do outro aparece.
inline void PhysicsWorld::SolveJoint(JointSolve& s) noexcept {
  const auto& lv = solverStorage_.linearVelocity;
  const auto& av = solverStorage_.angularVelocity;
  for (uint8_t i = 0; i < s.rowCount; ++i) {
    JointRow& r = s.rows[i];
    const float speed = Dot(av[s.sb] - av[s.sa], r.axis);
    const float old = r.impulse;
    r.impulse = std::clamp(old - r.mass * (speed + r.bias), r.lo, r.hi);
    ApplyJointTorque(s, r.axis * (r.impulse - old));
  }
  JointLock& l = s.lock;
  const Vec3 v = (lv[s.sb] + Cross(av[s.sb], l.rb)) - (lv[s.sa] + Cross(av[s.sa], l.ra)) + s.curve, w = av[s.sb] - av[s.sa];
  float speed[6], delta[6];
  for (int i = 0; i < l.size; ++i) speed[i] = (i < 3 ? At(v, i) : Dot(w, l.axis[i - 3])) + l.error[i] * s.biasRate;
  for (int i = 0; i < l.size; ++i) {
    float sum = 0.f;
    for (int c = 0; c < l.size; ++c) sum += l.inv[i][c] * speed[c];
    delta[i] = -sum * s.massScale - l.impulse[i] * s.impulseScale;
    l.impulse[i] += delta[i];
  }
  ApplyLockImpulse(s, delta);
}

// Guarda os impulsos para o proximo passo, mede a reacao e quebra o que passou da forca maxima.
inline void PhysicsWorld::StoreJointImpulses(const StepIO& io) {
  for (JointSolve& s : activeJoints_) {
    JointSlot& slot = *s.slot;
    const Joint& j = slot.joint;
    std::copy(std::begin(s.lock.impulse), std::end(s.lock.impulse), std::begin(slot.lockImpulse));
    std::fill(std::begin(slot.rowImpulse), std::end(slot.rowImpulse), 0.f);
    Vec3 torque;
    for (int i = 3; i < s.lock.size; ++i) torque += s.lock.axis[i - 3] * s.lock.impulse[i];
    for (uint8_t i = 0; i < s.rowCount; ++i) {
      slot.rowImpulse[s.rows[i].kind] = s.rows[i].impulse;
      torque += s.rows[i].axis * s.rows[i].impulse;
    }
    slot.state.force = Vec3{s.lock.impulse[0], s.lock.impulse[1], s.lock.impulse[2]}.Magnitude() / io.dt;
    slot.state.torque = torque.Magnitude() / io.dt;
    if ((j.breakForce > 0.f && slot.state.force > j.breakForce) || (j.breakTorque > 0.f && slot.state.torque > j.breakTorque)) {
      slot.state.broken = true;
      jointPairsDirty_ = true;
      ++stats.brokenJoints;
    }
  }
}

// Tira o erro que sobrou depois de andar, direto na pose e sem mexer na velocidade: por isso nao cria energia.
inline void PhysicsWorld::CorrectJointPositions(const StepIO& io) {
  constexpr int kRounds = 4;
  for (int round = 0; round < kRounds; ++round) {
    bool moved = false;
    for (JointSolve& s : activeJoints_) moved |= CorrectJoint(io, s);
    if (!moved) return;
  }
}

inline bool PhysicsWorld::CorrectJoint(const StepIO& io, JointSolve& s) const {
  constexpr float kTolerance = 2e-4f, kMaxStep = 0.2f;   // metros ou radianos
  const Joint& j = s.slot->joint;
  if (j.hertz > 0.f || s.slot->state.broken) return false;
  const Entity ents[2] = {j.bodyA, j.bodyB};
  JointLock l;
  LockGeometry(j, JointPose(io, j.bodyA), JointPose(io, j.bodyB), l);
  float worst = 0.f;
  for (int i = 0; i < l.size; ++i) worst = std::max(worst, std::fabs(l.error[i]));
  if (worst < kTolerance) return false;
  float invMass[2] = {};
  SymMat3 inertia[2];
  for (int k = 0; k < 2; ++k) {
    if (ents[k] == kNoEntity || !io.rb[ents[k]].IsDynamic()) continue;
    invMass[k] = io.rb[ents[k]].inverseMass;
    inertia[k] = InvInertiaWorldSym(io.rb[ents[k]], io.tf[ents[k]].rotation.ToMat3());
  }
  BuildLockMatrix(l, invMass[0] + invMass[1], inertia[0], inertia[1]);
  const float scale = worst > kMaxStep ? kMaxStep / worst : 1.f;
  float p[6] = {};
  for (int i = 0; i < l.size; ++i)
    for (int c = 0; c < l.size; ++c) p[i] -= l.inv[i][c] * l.error[c] * scale;
  const Vec3 push{p[0], p[1], p[2]};
  Vec3 turn;
  for (int i = 3; i < l.size; ++i) turn += l.axis[i - 3] * p[i];
  for (int k = 0; k < 2; ++k) {
    if (invMass[k] <= 0.f) continue;
    const float sign = k == 0 ? -1.f : 1.f;
    const uint8_t locks = io.rb[ents[k]].lockedAxes;
    const Vec3 move{locks & kLockPositionX ? 0.f : push.x, locks & kLockPositionY ? 0.f : push.y, locks & kLockPositionZ ? 0.f : push.z};
    io.tf[ents[k]].position += move * (sign * invMass[k]);
    Rotate(io.tf[ents[k]].rotation, inertia[k] * ((Cross(k == 0 ? l.ra : l.rb, push) + turn) * sign));
    SanitizePose(io.tf[ents[k]]);
  }
  return true;
}

}  // namespace Newtoon
