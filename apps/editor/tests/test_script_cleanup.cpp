// Teste do ToolScript_Cleanup (script_host.hpp): compila DLLs de verdade (MSVC) e conta as chamadas.
// Sem janela e sem GPU. Roda como Editor.ScriptCleanup.
#include "script_host.hpp"
#include "test_summary.hpp"

#include <cstdio>
#include <string>

static int g_fail = 0;
static void check(bool ok, const char* what) {
  if (!ok) { std::printf("FALHOU: %s\n", what); ++g_fail; }
}

// Quantos diagnosticos com o codigo dado tem o texto dado. A limpeza do script de teste registra TOOL-C011.
static int count(const char* code, const std::string& text) {
  int n = 0;
  for (const auto& d : tool::debug().history())
    if (d.code == code && d.message.find(text) != std::string::npos) ++n;
  return n;
}
static int cleaned(const char* name) { return count("TOOL-C011", std::string("[") + name + "] limpou"); }

#define HDR "#include \"tool/core/native_script_api.hpp\"\n"
#define CLEANUP "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Cleanup(ToolScriptCtx* ctx) "
static const char* kWithCleanup =
  HDR CLEANUP "{ float p[3]; ctx->lookupPos(ctx->host, \"alvo\", p); ctx->sendEvent(ctx->host, \"alvo\", \"fim\");"
  " ctx->logError(ctx->host, \"limpou\"); }\n";
static const char* kNoCleanup = HDR "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Start(ToolScriptCtx*) {}\n";
static const char* kCrashCleanup = HDR CLEANUP "{ (void)ctx; volatile int* p = nullptr; *p = 1; }\n";
static const char* kCrashUpdate =
  HDR "extern \"C\" TOOL_SCRIPT_EXPORT void ToolScript_Update(ToolScriptCtx*, float) { volatile int* p = nullptr; *p = 1; }\n"
  CLEANUP "{ ctx->logError(ctx->host, \"limpou\"); }\n";

static editor::ScriptHost::Entry entry(uint32_t id, const char* name, const char* src) {
  editor::ScriptHost::Entry en;
  en.entity = id; en.gen = 1; en.name = name; en.source = src;
  return en;
}

int main() {
  using editor::ScriptHost;
  int lookups = 0;
  auto wire = [&](ScriptHost& h) { h.lookup = [&](const std::string&, float out[3]) { ++lookups; out[0] = out[1] = out[2] = 0.f; return true; }; };
  auto start = [](ScriptHost& h, size_t i) { check(h.callStart(*h.instances().at(i)), "start roda"); };

  { // Stop: so quem iniciou, uma vez; comandos da limpeza sao descartados.
    tool::debug().reset();
    ScriptHost h; wire(h);
    h.open({entry(1, "A", kWithCleanup), entry(2, "B", kWithCleanup)});
    check(h.instances().size() == 2 && !h.instances()[0]->failed, "script com Cleanup compila");
    start(h, 0);
    h.close();
    check(cleaned("A") == 1, "close chama a limpeza de quem iniciou");
    check(cleaned("B") == 0, "quem nao iniciou nao e limpo");
    check(lookups == 1, "host valido na limpeza (lookupPos respondeu)");
    check(h.cmds.empty(), "no Stop os comandos da limpeza sao descartados");
    h.close();
    check(cleaned("A") == 1, "segundo close nao repete");
  }
  { // Recarga (open de novo): limpa a instancia antiga; a nova so e limpa se iniciar.
    tool::debug().reset();
    ScriptHost h; wire(h);
    h.open({entry(1, "A", kWithCleanup)});
    start(h, 0);
    h.open({entry(1, "A", kWithCleanup)});
    check(cleaned("A") == 1, "recarga chama a limpeza");
    h.close();
    check(cleaned("A") == 1, "instancia recarregada que nao iniciou nao e limpa");
  }
  { // Destrutor.
    tool::debug().reset();
    { ScriptHost h; wire(h); h.open({entry(1, "A", kWithCleanup)}); start(h, 0); }
    check(cleaned("A") == 1, "destrutor do host chama a limpeza");
  }
  { // Entidade destruida: remove() limpa e tira da lista; os comandos ficam para serem aplicados.
    tool::debug().reset();
    ScriptHost h; wire(h);
    h.open({entry(1, "A", kWithCleanup), entry(2, "B", kWithCleanup)});
    start(h, 0); start(h, 1);
    h.remove(1, 7);
    check(cleaned("A") == 0 && h.instances().size() == 2, "geracao diferente nao remove");
    h.remove(1, 1);
    check(cleaned("A") == 1 && cleaned("B") == 0 && h.instances().size() == 1, "remove limpa so a entidade destruida");
    check(h.cmds.size() == 1, "na destruicao o comando da limpeza fica na fila");
    h.remove(1, 1);
    h.close();
    check(cleaned("A") == 1 && cleaned("B") == 1, "depois do remove o close nao repete");
  }
  { // Script antigo sem Cleanup continua funcionando.
    tool::debug().reset();
    ScriptHost h;
    h.open({entry(1, "A", kNoCleanup)});
    start(h, 0);
    h.close();
    check(tool::debug().count(tool::Severity::Error) == 0, "script sem Cleanup fecha sem erro");
  }
  { // Falha na limpeza: relatada como as outras (TOOL-C005) e nao impede a limpeza dos demais.
    tool::debug().reset();
    ScriptHost h; wire(h);
    h.open({entry(1, "Ruim", kCrashCleanup), entry(2, "B", kWithCleanup)});
    start(h, 0); start(h, 1);
    h.close();
    check(count("TOOL-C005", "ToolScript_Cleanup") == 1, "crash na limpeza vira TOOL-C005");
    check(cleaned("B") == 1, "a limpeza seguinte roda mesmo assim");
  }
  { // Instancia que ja falhou nao executa mais nada, inclusive a limpeza.
    tool::debug().reset();
    ScriptHost h; wire(h);
    h.open({entry(1, "A", kCrashUpdate)});
    start(h, 0);
    check(!h.callUpdate(*h.instances()[0], 0.016f), "update quebra");
    h.close();
    check(cleaned("A") == 0, "instancia com falha nao e limpa");
  }
  return editor::tests::finish(g_fail);
}
