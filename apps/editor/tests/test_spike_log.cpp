// Testes sem janela: linha do registro de quadros lentos (spike_log.hpp). Roda no ctest como Editor.SpikeLog.
#include "spike_log.hpp"

#include <cstdio>
#include <string>

namespace {

int gFailures = 0;

void Check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (!ok) ++gFailures;
}

bool Has(const std::string& s, const char* part) { return s.find(part) != std::string::npos; }

}  // namespace

int main() {
  namespace sl = editor::spike_log;

  Check(sl::thresholdFromEnv(nullptr) == 0.f && sl::thresholdFromEnv("") == 0.f && sl::thresholdFromEnv("0") == 0.f,
        "sem variavel, vazia ou 0: registro desligado");
  Check(sl::thresholdFromEnv("1") == sl::kDefaultThresholdMs, "TOOL_SPIKE_LOG=1 usa o limite padrao de 25 ms");
  Check(sl::thresholdFromEnv("40") == 40.f, "outro numero vira o limite em ms");
  Check(sl::thresholdFromEnv("abc") == 0.f, "texto que nao e numero desliga");

  const sl::ZoneTime zones[] = {{"UI draw", 9.2f}, {"GPU readback", 30.f}, {"Events + input", 0.1f}, {"  Render > culling + draw list", 2.f}};
  const std::string line = sl::formatLine(1234, 45.5f, 44.3f, 0.7f, zones, 4);
  Check(Has(line, "#1234") && Has(line, "frame 45.5") && Has(line, "work 44.3") && Has(line, "wait 0.7"),
        "linha traz o indice, o tempo do quadro, o trabalho e a espera");
  Check(Has(line, "GPU readback 30.0") && Has(line, "UI draw 9.2") && Has(line, "Render > culling + draw list 2.0"),
        "linha traz as zonas com o tempo e sem o recuo das subzonas");
  Check(!Has(line, "Events + input"), "zona abaixo do minimo (0,5 ms) fica de fora");
  Check(line.find("GPU readback") < line.find("UI draw") && line.find("UI draw") < line.find("Render > culling"),
        "zonas saem da maior para a menor");
  Check(!line.empty() && line.back() != '\n', "a linha nao termina com quebra (quem grava poe)");

  std::printf("%d falha(s)\n", gFailures);
  return gFailures == 0 ? 0 : 1;
}
