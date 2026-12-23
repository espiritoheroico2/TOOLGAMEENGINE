// ToolEngine - ABI C++ nativa para scripts hot-reload (.tool.cpp -> DLL).
// Sem QuickJS, sem ponte JS, sem GC: codigo C++ compilado nativamente com acesso direto ao Transform e comandos do editor.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define TOOL_SCRIPT_API_VERSION 2u

#if defined(_WIN32)
  #define TOOL_SCRIPT_EXPORT __declspec(dllexport)
#else
  #define TOOL_SCRIPT_EXPORT __attribute__((visibility("default")))
#endif

#ifdef __cplusplus
extern "C" {
#endif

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
} ToolScriptCtx;

typedef void (*ToolScriptStartFn)(ToolScriptCtx* ctx);
typedef void (*ToolScriptUpdateFn)(ToolScriptCtx* ctx, float dt);
typedef void (*ToolScriptEventFn)(ToolScriptCtx* ctx, const char* eventName);
// ToolScript_Cleanup (opcional): uma vez por instancia iniciada, ao parar o Play, recarregar os scripts ou destruir o
// objeto. No Stop e na recarga os comandos enviados por ele sao descartados.
typedef void (*ToolScriptCleanupFn)(ToolScriptCtx* ctx);

#ifdef __cplusplus
}
#endif
