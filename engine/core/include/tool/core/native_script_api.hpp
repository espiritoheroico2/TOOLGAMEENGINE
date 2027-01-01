// ToolEngine - ABI C++ nativa para scripts hot-reload (.tool.cpp -> DLL).
// Sem QuickJS, sem ponte JS, sem GC: codigo C++ compilado nativamente com acesso direto ao Transform e comandos do editor.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define TOOL_SCRIPT_API_VERSION 16u

#if defined(_WIN32)
  #define TOOL_SCRIPT_EXPORT __declspec(dllexport)
#else
  #define TOOL_SCRIPT_EXPORT __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

// ABI 12. Consulta de fisica. O script usa tool::Physics e tool::Physics2D (script_physics.hpp).
enum { TOOL_CAST_RAY = 0, TOOL_CAST_ROUND = 1, TOOL_CAST_BOX = 2 };
// Em setVelocity (ABI 13): este valor num eixo mantem a velocidade que o corpo ja tem nele.
#define TOOL_KEEP_SPEED 3.0e38f

typedef struct ToolCastQuery {
  int space;             // 3 = mundo 3D, 2 = mundo 2D (z ignorado)
  int shape;             // TOOL_CAST_*
  float origin[3];       // comeco do raio, ou centro do volume
  float direction[3];    // qualquer tamanho; maxDistance e em metros
  float size[3];         // ROUND: raio em size[0]; BOX: metade de cada lado
  float rotation[3];     // so BOX, em graus; no 2D vale rotation[2]
  float maxDistance;
  bool draw;             // desenha a consulta na janela Scene
} ToolCastQuery;
typedef struct ToolCastHit {
  float point[3];
  float normal[3];
  float distance;
  bool inside;           // o volume ja comecou encostado neste corpo
  char name[40];         // nome do objeto
  char ref[40];          // referencia exata, aceita onde vai um nome
} ToolCastHit;

// ABI 13. Pedido de troca de cena. O script usa tool::loadScene e tool::changeSceneOnLoad (easy.hpp).
typedef struct ToolSceneRequest {
  int change;               // 0 = so preparar; 1 = trocar quando estiver pronta
  const char* scene;        // nome; NULL = pelo id, ou a que ja foi pedida
  int id;                   // posicao na janela Scenes; -1 = nao usa
  const char* miniScene;    // cena pequena jogada durante a espera; NULL = nenhuma
  const char* image;        // imagem na tela durante a espera; NULL = nenhuma
  const char* music;        // som em repeticao durante a espera; NULL = nenhum
  float fade[4];            // r, g, b e segundos; 0 segundo = sem fade
  float leaveTime;          // segundos entre o evento "scene_leaving" e a troca
  float minTime;            // espera minima com imagem ou mini cena
} ToolSceneRequest;

typedef struct ToolScriptCtx {
  uint32_t apiVersion;
  uint32_t entityIndex;
  uint32_t entityGen;
  const char* name;

  // Transform do objeto: leitura e escrita direta em memoria nativa (zero marshalling).
  float pos[3];
  float rot[3];
  float scale[3];

  double timeNow;
  float mouseDx;
  float mouseDy;

  void* host;
  void (*logInfo)(void* host, const char* msg);
  void (*logWarn)(void* host, const char* msg);
  void (*logError)(void* host, const char* msg);
  bool (*keyDown)(void* host, const char* key);
  bool (*keyPressed)(void* host, const char* key);
  void (*sendEvent)(void* host, const char* target, const char* ev);
  void (*setActive)(void* host, const char* target, bool on);
  void (*destroyObject)(void* host, const char* target, float delaySec);
  void (*setPosition)(void* host, const char* target, float x, float y, float z);
  void (*setRotation)(void* host, const char* target, float x, float y, float z);
  void (*setColor)(void* host, const char* target, float r, float g, float b);
  bool (*lookupPos)(void* host, const char* target, float outPos[3]);
  void (*spawnCopy)(void* host, const char* source, const char* newName, const float* pos3);
  // Propriedades do material do objeto: "roughness", "metallic", "emissive" (intensidade) e "opacity". Outros nomes sao recusados.
  void (*setMaterialValue)(void* host, const char* target, const char* prop, float value);
  // Corpo de fisica dinamico (3D ou 2D; no 2D o z e ignorado). Velocidade em m/s; impulso em kg*m/s.
  void (*setVelocity)(void* host, const char* target, float x, float y, float z);
  void (*addImpulse)(void* host, const char* target, float x, float y, float z);
  // Junta do tipo dobradica: liga o motor nessa velocidade (graus/s; 0 = segura parado).
  void (*setMotor)(void* host, const char* target, float degreesPerSecond);
  // Carro (Vehicle no chassi): acelerador e direcao de -1 a 1 (direita positiva), freio de 0 a 1. Vale ate o proximo pedido.
  void (*drive)(void* host, const char* target, float throttle, float steer, float brake);
  // Ragdoll: true solta o boneco na fisica, false devolve para a animacao.
  void (*setRagdoll)(void* host, const char* target, bool loose);
  // ABI 5. Barco e aviao: comandos de -1 a 1; valem ate o proximo pedido.
  void (*fly)(void* host, const char* target, float throttle, float pitch, float roll, float yaw);
  // ABI 5. Leituras: true se o ragdoll esta solto; vehicleState devolve false se o objeto nao e um veiculo.
  bool (*ragdollLoose)(void* host, const char* target);
  bool (*vehicleState)(void* host, const char* target, float* speed, float* rpm, int* gear);
  // ABI 6. O proprio objeto como alvo: indice+geracao, nao o nome (nomes podem repetir).
  const char* selfRef;
  // ABI 7. Animacao do Sprite: toca o clipe (o que ja toca segue, a nao ser com restart), muda "flipX", "flipY" ou "speed",
  // e le o clipe que esta tocando ("" = nenhum; o texto vale ate a proxima leitura).
  void (*spritePlay)(void* host, const char* target, const char* clip, bool restart);
  void (*spriteSet)(void* host, const char* target, const char* field, float value);
  const char* (*spriteClip)(void* host, const char* target);
  // ABI 8. Corpo de fisica, 3D ou 2D: velocidade em m/s, se esta apoiado no chao e o tipo (0 = nao tem, 1 = 3D, 2 = 2D).
  // Sem corpo devolve false, com tudo em zero.
  bool (*bodyState)(void* host, const char* target, float velocity[3], bool* grounded, int* kind);
  // Tags do Inspector. findByTag: referencia do objeto numero index com a tag ("" = acabou); o texto vale ate a proxima chamada.
  bool (*hasTag)(void* host, const char* target, const char* tag);
  const char* (*findByTag)(void* host, const char* tag, int index);
  // Variaveis do jogo: as mesmas do Narrative e do texto {nome} do Canvas. A escrita vale na hora.
  float (*varGet)(void* host, const char* name, float fallback);
  void (*varSet)(void* host, const char* name, float value);
  // ABI 9. Acao do Mapa de botoes: "jump" (primeiro mapa) ou "Player 2/jump". Vale para tecla, controle e botao do Canvas
  // com esse nome. Botao: value de 0 a 1; eixo: de -1 a 1. Devolve false, com tudo em zero, se a acao nao existe.
  bool (*actionState)(void* host, const char* action, float* value, bool* down, bool* pressed, bool* released);
  // Toque numero index no jogo (dedo ou mouse), fora dos botoes do Canvas: posicao de 0 a 1 na imagem, a partir do canto de
  // cima a esquerda, e o dedo (0 a 9, o mesmo ate sair). False = acabaram os toques.
  bool (*touchState)(void* host, int index, float position[2], int* finger, bool* pressed, bool* released);
  // ABI 11. Escala, movimento relativo, leitura de parametro (active/pos/rot/scale), Canvas e Particulas (paridade com Narrative).
  void (*setScale)(void* host, const char* target, float x, float y, float z);
  void (*moveBy)(void* host, const char* target, float dx, float dy, float dz);
  bool (*getParam)(void* host, const char* target, const char* param, float* outVal);
  void (*setCanvasVisible)(void* host, const char* target, bool visible);
  void (*setParticlesPlaying)(void* host, const char* target, bool playing);
  // ABI 12. Som: objeto com Audio Source, ou arquivo do projeto ("Assets/tiro.wav"; arquivo so toca, nao para).
  void (*setSoundPlaying)(void* host, const char* target, bool playing);
  bool (*castPhysics)(void* host, const ToolCastQuery* query, ToolCastHit* hit);
  // ABI 13. Troca de cena (falso = a cena nao existe), carga da cena pedida (-1 = nenhuma; 1 = pronta) e texto do Canvas.
  bool (*sceneRequest)(void* host, const ToolSceneRequest* request);
  float (*sceneProgress)(void* host);
  void (*setCanvasText)(void* host, const char* canvas, const char* element, const char* text);
  // ABI 14. Prende o mouse no jogo: sem cursor e sem borda. Esc solta; clicar no jogo prende de novo.
  void (*lockMouse)(void* host, bool on);
  // ABI 15. Camada de renderizacao pelo nome (o objeto e os filhos) e lente da camera: fovDegrees 0 = nao muda;
  // zoom 1 = normal, 4 = quatro vezes maior, 0 = nao muda. O Stop desfaz.
  void (*setRenderLayer)(void* host, const char* target, const char* layer);
  void (*setCameraLens)(void* host, const char* camera, float fovDegrees, float zoom);
  // ABI 16. Reticula de um Canvas: op 0 = tiro (abre a mira), 1 = mirando (value 1) ou nao (0).
  void (*reticleCommand)(void* host, const char* canvas, const char* element, int op, float value);
  // Filho, neto... de `parent` com esse nome (as copias de um molde tem partes com o mesmo nome). Vazio = nao tem.
  // Copia de um objeto: devolve o nome da copia, que ja aceita comandos; pos3 nulo = no lugar do original. Os dois textos
  // valem ate a proxima chamada.
  const char* (*childOf)(void* host, const char* parent, const char* name);
  const char* (*spawn)(void* host, const char* source, const float* pos3);
  uint32_t structSize;   // sempre por ultimo: preserva offsets dos campos anteriores
} ToolScriptCtx;

typedef uint32_t (*ToolScriptApiVersionFn)(void);

typedef void (*ToolScriptStartFn)(ToolScriptCtx* ctx);
typedef void (*ToolScriptUpdateFn)(ToolScriptCtx* ctx, float dt);
typedef void (*ToolScriptEventFn)(ToolScriptCtx* ctx, const char* eventName);
// ToolScript_Cleanup (opcional): uma vez por instancia iniciada, ao parar o Play, recarregar os scripts ou destruir o
// objeto. No Stop e na recarga os comandos enviados por ele sao descartados.
typedef void (*ToolScriptCleanupFn)(ToolScriptCtx* ctx);

#ifdef __cplusplus
}
#endif
