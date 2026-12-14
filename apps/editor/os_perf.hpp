// Ajustes de desempenho do processo no sistema operacional (TOOL_OS_PERF): prioridade do processo, EcoQoS,
// resolucao do timer e MMCSS para a thread principal. Sem janela nem arquivo; funcoes puras testaveis fora do Windows.
#pragma once
#include <string>
#include <string_view>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <avrt.h>
#include <timeapi.h>
#pragma comment(lib, "winmm.lib")
#pragma comment(lib, "avrt.lib")
#endif

namespace editor::os_perf {

// Opcoes lidas de TOOL_OS_PERF. Por padrao liga apenas prioridade acima do normal e desliga EcoQoS.
struct Options {
  bool aboveNormal = true;
  bool disableEcoQos = true;
  bool timer1ms = false;
  bool mmcss = false;
};

// Estado efetivamente aplicado no processo/thread (usado para log, sys.info e reversao em release).
struct Applied {
  bool aboveNormal = false;
  bool ecoQosOff = false;
  bool timer1ms = false;
  bool mmcss = false;
  void* mmcssHandle = nullptr;
};

namespace detail {

inline std::string_view trimAscii(std::string_view sv) {
  auto isSpace = [](char c) { return c == ' ' || c == '\t' || c == '\r' || c == '\n'; };
  while (!sv.empty() && isSpace(sv.front())) sv.remove_prefix(1);
  while (!sv.empty() && isSpace(sv.back())) sv.remove_suffix(1);
  return sv;
}

}  // namespace detail

// Interpreta o valor de TOOL_OS_PERF:
// - nulo ou vazio (ou so espacos): devolve o padrao;
// - "0" ou "off": desliga tudo;
// - lista separada por virgula com prio, noeco, timer, mmcss: liga apenas os tokens reconhecidos.
inline Options optionsFromEnv(const char* value) {
  if (!value) return Options{};
  const std::string_view trimmed = detail::trimAscii(std::string_view(value));
  if (trimmed.empty()) return Options{};
  if (trimmed == "0" || trimmed == "off") return Options{false, false, false, false};

  Options out{false, false, false, false};
  std::size_t start = 0;
  while (start <= trimmed.size()) {
    const std::size_t comma = trimmed.find(',', start);
    const std::size_t end = comma == std::string_view::npos ? trimmed.size() : comma;
    const std::string_view tok = detail::trimAscii(trimmed.substr(start, end - start));
    if (tok == "prio") {
      out.aboveNormal = true;
    } else if (tok == "noeco") {
      out.disableEcoQos = true;
    } else if (tok == "timer") {
      out.timer1ms = true;
    } else if (tok == "mmcss") {
      out.mmcss = true;
    }
    if (comma == std::string_view::npos) break;
    start = comma + 1;
  }
  return out;
}

// Aplica os ajustes pedidos no sistema operacional. Fora do Windows devolve tudo falso.
inline Applied apply(const Options& opts) {
  Applied out;
#ifdef _WIN32
  if (opts.aboveNormal) {
    // Ajuda: reduz preempcao do editor por tarefas comuns em segundo plano.
    // Risco: se o editor saturar a CPU, pode competir mais forte com outros apps interativos.
    if (::SetPriorityClass(::GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS) != 0) {
      out.aboveNormal = true;
    }
  }

  if (opts.disableEcoQos) {
    // Ajuda: impede que o Windows rebaixe o editor para nucleos de eficiencia (EcoQoS) em CPUs hibridas.
    // Risco: aumenta o consumo de energia e aquecimento quando em bateria.
#ifdef PROCESS_POWER_THROTTLING_CURRENT_VERSION
    PROCESS_POWER_THROTTLING_STATE state{};
    state.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
    state.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
    state.StateMask = 0;
    if (::SetProcessInformation(::GetCurrentProcess(), ProcessPowerThrottling, &state, sizeof(state)) != 0) {
      out.ecoQosOff = true;
    }
#endif
  }

  if (opts.timer1ms) {
    // Ajuda: melhora a precisao do Sleep do limitador de quadros para ~1 ms (padrao costuma ser ~15.6 ms).
    // Risco: eleva interrupcoes do sistema e gasto de bateria; exige timeEndPeriod(1) ao sair.
    if (::timeBeginPeriod(1) == TIMERR_NOERROR) {
      out.timer1ms = true;
    }
  }

  if (opts.mmcss) {
    // Ajuda: registra a thread atual no MMCSS ("Games") para reduzir latencia de escalonamento e quedas de quadro.
    // Risco: prioridade elevada sobre outras threads do sistema; pode falhar se o servico MMCSS estiver parado.
    DWORD idx = 0;
    HANDLE handle = ::AvSetMmThreadCharacteristicsW(L"Games", &idx);
    if (handle != nullptr) {
      out.mmcss = true;
      out.mmcssHandle = handle;
    }
  }
#else
  (void)opts;
#endif
  return out;
}

// Desfaz os ajustes que exigem liberacao explicita (timer de 1 ms e handle do MMCSS na thread atual).
inline void release(const Applied& applied) {
#ifdef _WIN32
  if (applied.mmcss && applied.mmcssHandle != nullptr) {
    ::AvRevertMmThreadCharacteristics(static_cast<HANDLE>(applied.mmcssHandle));
  }
  if (applied.timer1ms) {
    ::timeEndPeriod(1);
  }
#else
  (void)applied;
#endif
}

// Texto curto para log inicial e para o comando sys.info (ex.: "prio=on eco=off timer=1ms mmcss=off").
inline std::string describe(const Applied& applied) {
  std::string s;
  s += "prio=";
  s += applied.aboveNormal ? "on" : "off";
  s += " eco=";
  s += applied.ecoQosOff ? "off" : "default";
  s += " timer=";
  s += applied.timer1ms ? "1ms" : "default";
  s += " mmcss=";
  s += applied.mmcss ? "on" : "off";
  return s;
}

// Resolucao dinamica de 1 ms para o timer do Windows enquanto o limitador manual de FPS estiver ativo.
// Seguro para chamar a cada quadro: so invoca timeBeginPeriod/timeEndPeriod na transicao e reverte no destrutor.
class DynamicTimer1ms {
public:
  DynamicTimer1ms() = default;
  ~DynamicTimer1ms() { set(false); }
  DynamicTimer1ms(const DynamicTimer1ms&) = delete;
  DynamicTimer1ms& operator=(const DynamicTimer1ms&) = delete;

  bool set(bool enable) {
    if (enable == active_) return active_;
#ifdef _WIN32
    if (enable) {
      if (::timeBeginPeriod(1) == TIMERR_NOERROR) active_ = true;
    } else {
      ::timeEndPeriod(1);
      active_ = false;
    }
#else
    active_ = enable;
#endif
    return active_;
  }
  bool active() const { return active_; }

private:
  bool active_ = false;
};

}  // namespace editor::os_perf
