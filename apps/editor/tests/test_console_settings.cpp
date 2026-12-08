// Testes sem janela: tabela unica chave -> getter/setter das configuracoes de render da cena (console_settings.hpp),
// usada por settings.get e settings.set do Console.
#include "console_settings.hpp"

#include <cmath>
#include <cstdio>
#include <set>
#include <string>

namespace {
int gFailures = 0;
void Check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (!ok) ++gFailures;
}
}  // namespace

int main() {
  namespace cs = editor::console_settings;
  editor::RenderSettings rs;

  {  // chaves da especificacao existem; busca ignora maiusculas; chaves unicas
    for (const char* k : {"rayTracing", "rtBackend", "fsr1", "occlusionMode", "shadows", "textureFilter"})
      Check(cs::find(k) != nullptr, (std::string("chave existe: ") + k).c_str());
    Check(cs::find("RAYTRACING") == cs::find("rayTracing") && cs::find("rayTracing"), "busca sem diferenca de maiusculas");
    Check(cs::find("naoExiste") == nullptr, "chave desconhecida = nullptr");
    std::set<std::string> seen;
    bool unique = true;
    for (const auto& e : cs::table()) unique = unique && seen.insert(cs::lower(e.key)).second;
    Check(unique && cs::table().size() >= 30, "chaves unicas e tabela com pelo menos 30 entradas");
  }

  {  // bool: ida e volta, formatos aceitos
    const cs::Entry* e = cs::find("shadows");
    std::string err;
    err = cs::set(*e, rs, "false");
    Check(err.empty() && !rs.lighting.shadows && cs::valueText(*e, rs) == "false" && cs::valueJson(*e, rs) == "false", "bool: set false / get");
    err = cs::set(*e, rs, "on");
    Check(err.empty() && rs.lighting.shadows, "bool: aceita on");
    err = cs::set(*e, rs, "0");
    Check(err.empty() && !rs.lighting.shadows, "bool: aceita 0");
    err = cs::set(*e, rs, "talvez");
    Check(!err.empty() && !rs.lighting.shadows, "bool: valor invalido recusado sem alterar");
  }

  {  // int com faixa: rtBackend 0..3
    const cs::Entry* e = cs::find("rtBackend");
    Check(cs::set(*e, rs, "2").empty() && rs.lighting.rtBackend == 2 && cs::valueText(*e, rs) == "2", "int: set 2");
    Check(!cs::set(*e, rs, "4").empty() && rs.lighting.rtBackend == 2, "int: 4 fora da faixa, nao altera");
    Check(!cs::set(*e, rs, "-1").empty() && rs.lighting.rtBackend == 2, "int: -1 fora da faixa");
    Check(!cs::set(*e, rs, "1.5").empty() && rs.lighting.rtBackend == 2, "int: decimal recusado");
    Check(!cs::set(*e, rs, "abc").empty() && !cs::set(*e, rs, "").empty(), "int: texto e vazio recusados");
  }

  {  // float com faixa: drawDistance 0..20000, nan recusado
    const cs::Entry* e = cs::find("drawDistance");
    Check(cs::set(*e, rs, "250.5").empty() && std::fabs(rs.drawDistance - 250.5f) < 1e-4f, "float: set 250.5");
    Check(cs::valueText(*e, rs) == "250.5" && cs::valueJson(*e, rs) == "250.5", "float: texto sem zeros sobrando");
    Check(!cs::set(*e, rs, "-1").empty() && !cs::set(*e, rs, "20001").empty() && std::fabs(rs.drawDistance - 250.5f) < 1e-4f,
          "float: fora da faixa recusado");
    Check(!cs::set(*e, rs, "nan").empty() && !cs::set(*e, rs, "inf").empty() && !cs::set(*e, rs, "1e999").empty(), "float: nan/inf recusados");
  }

  {  // enum: occlusionMode gpu/cpu/off, por nome ou indice
    const cs::Entry* e = cs::find("occlusionMode");
    Check(cs::valueText(*e, rs) == "gpu" && cs::valueJson(*e, rs) == "\"gpu\"", "enum: padrao gpu, json com aspas");
    Check(cs::set(*e, rs, "CPU").empty() && rs.occlusionMode == "cpu", "enum: set por nome sem diferenca de maiusculas");
    Check(cs::set(*e, rs, "2").empty() && rs.occlusionMode == "off", "enum: set por indice");
    Check(!cs::set(*e, rs, "turbo").empty() && rs.occlusionMode == "off", "enum: nome invalido recusado");
    Check(!cs::set(*e, rs, "3").empty(), "enum: indice fora da faixa recusado");
  }

  {  // enum: textureFilter nearest..aniso16
    const cs::Entry* e = cs::find("textureFilter");
    Check(e && cs::valueText(*e, rs) == "aniso8" && cs::valueJson(*e, rs) == "\"aniso8\"", "textureFilter: padrao aniso8");
    Check(cs::set(*e, rs, "nearest").empty() && rs.textureFilter == 0, "textureFilter: nearest");
    Check(cs::set(*e, rs, "bilinear").empty() && rs.textureFilter == 1, "textureFilter: bilinear");
    Check(cs::set(*e, rs, "trilinear").empty() && rs.textureFilter == 2, "textureFilter: trilinear");
    Check(cs::set(*e, rs, "aniso2").empty() && rs.textureFilter == 3, "textureFilter: aniso2");
    Check(cs::set(*e, rs, "aniso4").empty() && rs.textureFilter == 4, "textureFilter: aniso4");
    Check(cs::set(*e, rs, "ANISO16").empty() && rs.textureFilter == 6, "textureFilter: aniso16");
    Check(!cs::set(*e, rs, "aniso32").empty() && rs.textureFilter == 6, "textureFilter: invalido recusado");
  }

  {  // campos de lighting unsigned e FSR
    Check(cs::set(*cs::find("csmCascades"), rs, "4").empty() && rs.lighting.csmCascades == 4u, "u32: csmCascades 4");
    Check(!cs::set(*cs::find("csmCascades"), rs, "5").empty(), "u32: csmCascades 5 recusado");
    Check(cs::set(*cs::find("fsr1"), rs, "true").empty() && rs.fsr1, "fsr1 liga");
    Check(cs::set(*cs::find("fsrSharpness"), rs, "0.75").empty() && std::fabs(rs.fsrSharpness - 0.75f) < 1e-4f, "fsrSharpness");
    const cs::Entry* giDbg = cs::find("probeGiDebug");
    Check(giDbg != nullptr && cs::valueText(*giDbg, rs) == "false" && !rs.lighting.probeGiDebug, "probeGiDebug existe e padrao false");
    Check(giDbg && cs::set(*giDbg, rs, "true").empty() && rs.lighting.probeGiDebug, "probeGiDebug aceita true");
    Check(giDbg && cs::set(*giDbg, rs, "false").empty() && !rs.lighting.probeGiDebug, "probeGiDebug aceita false");
  }

  {  // todas as entradas: get -> set do mesmo texto nao muda nada (ida e volta)
    editor::RenderSettings a;
    editor::RenderSettings b;
    bool roundTrip = true;
    for (const auto& e : cs::table()) {
      const std::string v = cs::valueText(e, a);
      if (!cs::set(e, b, v).empty()) { std::printf("  ida e volta falhou: %s = %s\n", e.key.c_str(), v.c_str()); roundTrip = false; }
      if (cs::valueText(e, b) != v) { std::printf("  valor mudou: %s\n", e.key.c_str()); roundTrip = false; }
    }
    Check(roundTrip, "toda entrada: valor padrao reaplicado como texto e aceito e identico");
  }

  {  // lista de chaves para settings.get sem argumento
    const std::string j = cs::keysJson();
    Check(j.front() == '[' && j.back() == ']' && j.find("\"rayTracing\"") != std::string::npos, "keysJson lista as chaves");
    Check(cs::keysText().find("rayTracing") != std::string::npos, "keysText lista as chaves");
  }

  std::printf("%s\n", gFailures == 0 ? "ConsoleSettings OK" : "ConsoleSettings FALHOU");
  return gFailures == 0 ? 0 : 1;
}
