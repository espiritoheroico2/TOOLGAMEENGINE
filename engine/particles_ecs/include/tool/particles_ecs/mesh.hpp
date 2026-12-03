// ToolEngine - Particulas ECS: malhas simples (dados de vertice e triangulo) e biblioteca de malhas.
// A biblioteca nao envia nada a GPU: entrega posicoes e indices. O renderizador faz o upload e guarda o seu proprio id.
#pragma once
#include <string>
#include <vector>

#include "tool/particles_ecs/types.hpp"

namespace tool::particles_ecs {

// Malha em memoria: posicoes xyz por vertice e indices de triangulo.
struct MeshData {
  std::string name;               // nome unico (usado para achar a malha pelo nome)
  std::vector<f32> positions;     // x, y, z por vertice (3 floats cada)
  std::vector<u32> indices;       // 3 indices por triangulo
  u32 vertexCount() const { return static_cast<u32>(positions.size() / 3); }
  u32 triangleCount() const { return static_cast<u32>(indices.size() / 3); }
};

// Biblioteca de malhas. Ja vem com as malhas simples embutidas: "quad", "cube" e "sphere".
class MeshLibrary {
public:
  MeshLibrary();

  // Adiciona uma malha e devolve o seu id.
  u32 add(MeshData mesh);
  // Malha do id, ou nullptr se o id for invalido.
  const MeshData* get(u32 id) const;
  // Id da malha com este nome, ou kNone.
  u32 find(const std::string& name) const;
  // Quantas malhas existem.
  u32 count() const { return static_cast<u32>(items_.size()); }

  // Geradores das malhas embutidas. Quad: retangulo de lado 1 no plano XY, centrado na origem.
  static MeshData makeQuad();
  // Cubo de lado 1 centrado na origem (8 vertices compartilhados, 12 triangulos).
  static MeshData makeCube();
  // Esfera UV com `slices` meridianos e `stacks` paralelos, raio 0.5 (minimo 3 e 2).
  static MeshData makeSphere(u32 slices, u32 stacks);

private:
  std::vector<MeshData> items_;
};

} // namespace tool::particles_ecs
