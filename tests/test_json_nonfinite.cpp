// Testes sem janela: serializacao de numeros nao finitos (NaN, +inf, -inf) no Json.
#include "tool/core/json.hpp"

#include <cmath>
#include <cstdio>
#include <limits>
#include <string>

namespace {

int gChecks = 0;
int gFailures = 0;

void Check(bool ok, const char* what) {
  ++gChecks;
  std::printf("%s: %s\n", ok ? "ok" : "FALHA", what);
  if (!ok) ++gFailures;
}

bool Has(const std::string& s, const char* sub) {
  return s.find(sub) != std::string::npos;
}

bool ValidFiniteOrNull(const tool::Json& j) {
  if (j.isNull()) return true;
  if (j.isNumber()) return std::isfinite(j.asNumber());
  return false;
}

}  // namespace

int main() {
  using tool::Json;

  const double qnan = std::numeric_limits<double>::quiet_NaN();
  const double snan = std::numeric_limits<double>::signaling_NaN();
  const double pinf = std::numeric_limits<double>::infinity();
  const double ninf = -std::numeric_limits<double>::infinity();

  // 1) Valores escalares isolados: NaN, -NaN, sNaN, +inf e -inf
  {
    const struct {
      double val;
      const char* label;
    } casos[] = {
        {qnan, "quiet_NaN"},
        {-qnan, "-quiet_NaN"},
        {snan, "signaling_NaN"},
        {pinf, "+infinity"},
        {ninf, "-infinity"},
    };

    for (const auto& c : casos) {
      const Json j(c.val);
      const std::string dumped = j.dump();
      const auto reparsed = Json::parse(dumped);
      const bool noTokens = !Has(dumped, "nan") && !Has(dumped, "NaN") && !Has(dumped, "inf") && !Has(dumped, "Inf");
      Check(noTokens, (std::string("saida sem tokens invalidos para ") + c.label).c_str());
      Check(reparsed.has_value() && ValidFiniteOrNull(*reparsed),
            (std::string("saida relida sem erro como null ou numero finito para ") + c.label).c_str());
    }
  }

  // 2) Objeto misto com finitos e nao finitos
  {
    Json obj = Json::object();
    obj.set("a", qnan);
    obj.set("b", pinf);
    obj.set("c", ninf);
    obj.set("finito", 1.5);
    obj.set("negzero", -0.0);

    const std::string dumped = obj.dump();
    const auto reparsed = Json::parse(dumped);
    Check(!Has(dumped, "nan") && !Has(dumped, "inf"), "objeto nao emite nan nem inf na serializacao");
    Check(reparsed.has_value() && reparsed->isObject(), "objeto serializado com nao finitos rele sem erro");
    if (reparsed && reparsed->isObject()) {
      Check(ValidFiniteOrNull((*reparsed)["a"]), "campo nan vira null ou numero finito ao reler");
      Check(ValidFiniteOrNull((*reparsed)["b"]), "campo +inf vira null ou numero finito ao reler");
      Check(ValidFiniteOrNull((*reparsed)["c"]), "campo -inf vira null ou numero finito ao reler");
      Check((*reparsed)["finito"].isNumber() && std::abs((*reparsed)["finito"].asNumber() - 1.5) < 1e-12,
            "campo finito preserva valor apos roundtrip");
      Check((*reparsed)["negzero"].isNumber() && std::isfinite((*reparsed)["negzero"].asNumber()),
            "campo -0.0 continua numero finito ao reler");
    }
  }

  // 3) Array com NaN, +inf, -inf e numero finito
  {
    Json arr = Json::array();
    arr.push(qnan);
    arr.push(pinf);
    arr.push(ninf);
    arr.push(42.0);

    const std::string dumped = arr.dump();
    const auto reparsed = Json::parse(dumped);
    Check(reparsed.has_value() && reparsed->isArray() && reparsed->items().size() == 4,
          "array com nao finitos rele com os 4 elementos");
    if (reparsed && reparsed->isArray() && reparsed->items().size() == 4) {
      Check(ValidFiniteOrNull(reparsed->items()[0]), "item 0 (NaN) valido apos reler");
      Check(ValidFiniteOrNull(reparsed->items()[1]), "item 1 (+inf) valido apos reler");
      Check(ValidFiniteOrNull(reparsed->items()[2]), "item 2 (-inf) valido apos reler");
      Check(reparsed->items()[3].isNumber() && reparsed->items()[3].asNumber() == 42.0,
            "item 3 finito preservado no array");
    }
  }

  // 4) Parser estrito rejeita literais nao-JSON se aparecerem na entrada
  for (const char* bad : {"nan", "NaN", "inf", "-inf", "Infinity", "1e999"}) {
    Check(!Json::parse(bad).has_value(), (std::string("parser rejeita literal invalido: ") + bad).c_str());
  }

  std::printf("%d/%d check(s) falharam\n", gFailures, gChecks);
  return gFailures == 0 ? 0 : 1;
}
