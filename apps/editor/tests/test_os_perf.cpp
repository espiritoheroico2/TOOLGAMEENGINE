// Testes sem janela: interpretacao de TOOL_OS_PERF e texto de status (os_perf.hpp).
#include "os_perf.hpp"

#include <cstdio>
#include <string>

namespace {

int gFailures = 0;

void Check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (!ok) ++gFailures;
}

}  // namespace

int main() {
  namespace op = editor::os_perf;

  {
    const op::Options o = op::optionsFromEnv(nullptr);
    Check(o.aboveNormal && o.disableEcoQos && !o.timer1ms && !o.mmcss, "nulo usa o padrao");
  }
  {
    const op::Options o = op::optionsFromEnv("");
    Check(o.aboveNormal && o.disableEcoQos && !o.timer1ms && !o.mmcss, "vazio usa o padrao");
  }
  {
    const op::Options o = op::optionsFromEnv("   ");
    Check(o.aboveNormal && o.disableEcoQos && !o.timer1ms && !o.mmcss, "so espacos usa o padrao");
  }
  {
    const op::Options o = op::optionsFromEnv("0");
    Check(!o.aboveNormal && !o.disableEcoQos && !o.timer1ms && !o.mmcss, "0 desliga tudo");
  }
  {
    const op::Options o = op::optionsFromEnv("off");
    Check(!o.aboveNormal && !o.disableEcoQos && !o.timer1ms && !o.mmcss, "off desliga tudo");
  }
  {
    const op::Options o = op::optionsFromEnv(" off ");
    Check(!o.aboveNormal && !o.disableEcoQos && !o.timer1ms && !o.mmcss, "off com espacos desliga tudo");
  }
  {
    const op::Options o = op::optionsFromEnv("prio,timer");
    Check(o.aboveNormal && !o.disableEcoQos && o.timer1ms && !o.mmcss, "prio,timer liga so esses dois");
  }
  {
    const op::Options o = op::optionsFromEnv("noeco,mmcss");
    Check(!o.aboveNormal && o.disableEcoQos && !o.timer1ms && o.mmcss, "noeco,mmcss liga so esses dois");
  }
  {
    const op::Options o = op::optionsFromEnv("prio,noeco,timer,mmcss");
    Check(o.aboveNormal && o.disableEcoQos && o.timer1ms && o.mmcss, "todos os quatro tokens ligam tudo");
  }
  {
    const op::Options o = op::optionsFromEnv("  prio ,  timer  ");
    Check(o.aboveNormal && !o.disableEcoQos && o.timer1ms && !o.mmcss, "espacos ao redor dos tokens sao aceitos");
  }
  {
    const op::Options o = op::optionsFromEnv("prio,,desconhecido,outro,mmcss,");
    Check(o.aboveNormal && !o.disableEcoQos && !o.timer1ms && o.mmcss, "tokens desconhecidos e vazios sao ignorados");
  }
  {
    const op::Options o = op::optionsFromEnv("desconhecido");
    Check(!o.aboveNormal && !o.disableEcoQos && !o.timer1ms && !o.mmcss, "so token desconhecido deixa tudo desligado");
  }

  {
    const op::Applied a{true, true, true, false};
    Check(op::describe(a) == "prio=on eco=off timer=1ms mmcss=off", "describe com prio, eco desligado e timer 1ms");
  }
  {
    const op::Applied a{};
    Check(op::describe(a) == "prio=off eco=default timer=default mmcss=off", "describe com tudo desligado");
  }
  {
    const op::Applied a{false, true, false, true};
    Check(op::describe(a) == "prio=off eco=off timer=default mmcss=on", "describe com eco desligado e mmcss ligado");
  }

  {
    op::DynamicTimer1ms dyn;
    Check(!dyn.active(), "DynamicTimer1ms comeca desligado");
    Check(dyn.set(true) == dyn.active(), "DynamicTimer1ms set(true) consistente com active()");
    Check(!dyn.set(false) && !dyn.active(), "DynamicTimer1ms set(false) desliga");
  }

  std::printf("%d falha(s)\n", gFailures);
  return gFailures == 0 ? 0 : 1;
}
