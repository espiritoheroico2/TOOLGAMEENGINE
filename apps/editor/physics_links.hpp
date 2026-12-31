// physics_links.hpp - juntas, veiculos e ragdolls do Play: ligam os componentes de physics_link_comps.hpp a Newtoon.
// Ordem no Play: collect (antes de soltar os corpos dos pais), build (depois do Rebuild), step (antes de Simulate) e
// sync (depois que as poses voltaram para a cena, antes de ClearEvents).
#pragma once
#include "components.hpp"
#include "tool/physics/newtoon.hpp"

#include <string>
#include <cstdint>
#include <unordered_set>
#include <vector>

namespace editor {

struct Editor;
struct PlayRuntime;

struct PhysicsLinks {
  struct JointLink {
    tool::Entity owner;
    Newtoon::JointId id = Newtoon::kNoJoint;
  };
  struct WheelLink {
    tool::Entity e;
    Newtoon::Quat rest;                       // rotacao da roda vista do chassi
  };
  struct VehicleLink {
    tool::Entity chassis;
    Newtoon::VehicleId id = Newtoon::kNoVehicle;
    std::vector<WheelLink> wheels;            // mesma ordem de Newtoon::Vehicle::wheels
    float throttle = 0.f, steer = 0.f, brake = 0.f;   // pedido dos scripts, somado ao do jogador
    float pitch = 0.f, roll = 0.f, yaw = 0.f;         // idem, para o que voa
    float lever = 0.f;                                // potencia guardada (aviao e helicoptero sem piloto automatico), de 0 a 1
  };
  struct RagdollMemberLink {
    tool::Entity e;
    int merged = -1;                          // posicao em parts de quem o leva (modo simplificado); -1 = corpo proprio
    Newtoon::Collider shape;
    float mass = 0.f;
    tool::Entity up;                          // pai e pose local de antes de soltar: a animacao volta para eles
    Transform local;
  };
  struct RagdollLink {
    tool::Entity root;
    std::vector<RagdollMemberLink> members;   // na ordem da hierarquia
    std::vector<tool::Entity> parts;          // membros com corpo
    std::vector<int> parent;                  // posicao em parts; -1 = parte raiz
    std::vector<tool::Entity> animated;       // objetos com Animator que param enquanto ele esta solto
    Newtoon::RagdollController control;
    std::vector<Newtoon::Transform> last;     // pose animada do quadro anterior e o movimento que ela tinha
    std::vector<Newtoon::Vec3> vel, spin;
    std::vector<int> body;                    // corpo de cada parte neste quadro, ou -1
    bool solid = false;                       // as partes animadas ocupam lugar na fisica
    int mover = -1;                           // corpo da raiz que carrega o personagem animado
    Newtoon::Rigidbody moverBody;
    Newtoon::Vec3 rootFromMain;               // da parte principal (y: do ponto mais baixo) ate a raiz, ao soltar
    Transform rootPose;
  };
  std::vector<JointLink> joints;
  std::vector<VehicleLink> vehicles;
  std::vector<RagdollLink> ragdolls;
  std::unordered_set<std::uint64_t> dollMembers;   // membros de todos os bonecos: pertence ou nao, sem percorrer a lista
  std::vector<int> heldBody;                  // por corpo, neste quadro: boneco animado dono dele, ou -1
  std::vector<tool::Entity> triedDolls;       // ja lidos neste Play, mesmo os recusados (o aviso sai uma vez)
};

// Le a hierarquia (rodas do carro, partes do boneco) e solta dos pais tudo que a fisica move.
void collectPhysicsLinks(Editor& ed);
void buildPhysicsLinks(Editor& ed);
// Objetos que chegam com o Play andando (copia, objeto ativado, componente novo): corpos, carro, boneco e juntas deles.
void joinPhysics(Editor& ed, const std::vector<tool::Entity>& born);
void stepPhysicsLinks(Editor& ed, float dt);
void syncPhysicsLinks(Editor& ed);

// Comandos de script. Falso = o objeto nao tem esse recurso neste Play.
bool setJointMotor(Editor& ed, tool::Entity e, float degreesPerSecond);
bool driveVehicle(Editor& ed, tool::Entity e, float throttle, float steer, float brake);
bool flyVehicle(Editor& ed, tool::Entity e, float throttle, float pitch, float roll, float yaw);   // de -1 a 1
bool setRagdoll(Editor& ed, tool::Entity e, bool loose);

// Leitura para scripts.
bool ragdollLoose(const Editor& ed, tool::Entity e);
void pauseLooseAnimators(Editor& ed);           // boneco que ja nasce solto: os Animators sao criados depois da fisica
struct VehicleState { float speed = 0.f, rpm = 0.f; int gear = 0; };   // m/s para a frente, giro e marcha (-1 = re)
bool vehicleState(const Editor& ed, tool::Entity e, VehicleState& out);

// O que falta no objeto para a junta, a roda, o carro ou o ragdoll funcionar. Texto em ingles (chave de traducao);
// vazio = nada a corrigir.
std::string physicsLinkProblem(Editor& ed, tool::Entity e);

// Vehicle Engine com o primeiro preset; sem corpo fisico, cria um dinamico com o peso dele.
void addVehicleEngine(Editor& ed, tool::Entity e);

// Rodas prontas no chassi (botao do Inspector), conforme o tipo: carro 4, moto 2, aviao 3, barco e helicoptero nenhuma.
void addVehicleWheels(Editor& ed, tool::Entity chassis);

}  // namespace editor
