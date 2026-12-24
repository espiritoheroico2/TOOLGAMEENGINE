// Testes sem janela: parser e registro de comandos do console (console_cmd.hpp).
#include "console_cmd.hpp"

#include <cstdio>
#include <optional>
#include <optional>
#include <stdexcept>
#include <string>

namespace {

int gFailures = 0;

void Check(bool ok, const char* what) {
  std::printf("%s: %s\n", ok ? "ok" : "FALHOU", what);
  if (!ok) ++gFailures;
}

bool StartsWith(const std::string& s, const std::string& prefix) {
  return s.size() >= prefix.size() && s.compare(0, prefix.size(), prefix) == 0;
}

bool Contains(const std::string& s, const std::string& sub) {
  return s.find(sub) != std::string::npos;
}

}  // namespace

int main() {
  namespace cc = editor::console_cmd;

  {  // parse de tokens simples e normalizacao para minusculas
    const cc::Parsed p = cc::parse("  Camera.Orbit   10   20 \r\n");
    Check(p.error.empty(), "parse simples sem erro");
    Check(p.name == "camera.orbit", "nome do comando normalizado para minusculas");
    Check(p.pos.size() == 2 && p.pos[0] == "10" && p.pos[1] == "20", "tokens posicionais simples");
    Check(p.named.empty(), "sem argumentos nomeados");
  }

  {  // aspas, escapes e token vazio entre aspas
    const cc::Parsed p = cc::parse("echo \"texto com espacos\" \"aspas \\\"ok\\\" barra \\\\\" \"\"");
    Check(p.error.empty(), "parse com aspas e escapes sem erro");
    Check(p.name == "echo", "nome com aspas nos argumentos");
    Check(p.pos.size() == 3, "tres tokens posicionais com aspas");
    Check(p.pos[0] == "texto com espacos", "aspas agrupam espacos");
    Check(p.pos[1] == "aspas \"ok\" barra \\", "escapes de aspas e barra invertida");
    Check(p.pos[2].empty(), "aspas vazias viram string vazia");
  }

  {  // nome=valor com e sem aspas, casos invalidos como posicional e chave repetida
    const cc::Parsed p = cc::parse("obj.mover X=10 nome=\"Cubo Azul\" vazio= =pos 1a=pos \"a=b\" a\"b\"=c");
    Check(p.error.empty(), "parse de nome=valor sem erro");
    Check(p.named.size() == 3, "tres argumentos nomeados validos");
    Check(p.named.at("x") == "10", "chave normalizada para minusculas");
    Check(p.named.at("nome") == "Cubo Azul", "nome=valor com aspas e preservacao de maiusculas no valor");
    Check(p.named.at("vazio").empty(), "a= sem valor vira nomeado com valor vazio");
    Check(p.pos.size() == 4 && p.pos[0] == "=pos" && p.pos[1] == "1a=pos" &&
              p.pos[2] == "a=b" && p.pos[3] == "ab=c",
          "tokens fora do padrao [a-z][a-z0-9_.-]* ou com aspas viram posicionais");

    const cc::Parsed dup = cc::parse("cmd a=1 A=2");
    Check(dup.error == "argumento repetido: a", "chave repetida gera erro de parse");
  }

  {  // comentario, linha vazia, aspas sem fechar e linha longa
    const cc::Parsed c1 = cc::parse("# isto e um comentario");
    Check(c1.error.empty() && c1.name.empty(), "comentario tem name e error vazios");
    const cc::Parsed c2 = cc::parse("   # comentario indentado");
    Check(c2.error.empty() && c2.name.empty(), "comentario com espacos antes tambem e comentario");

    const cc::Parsed e1 = cc::parse("");
    Check(e1.name.empty() && e1.error == "linha vazia", "linha vazia gera erro linha vazia");
    const cc::Parsed e2 = cc::parse(" \t\r\n ");
    Check(e2.name.empty() && e2.error == "linha vazia", "so espacos gera erro linha vazia");

    const cc::Parsed q1 = cc::parse("echo \"sem fechar");
    Check(q1.error == "aspas sem fechar", "aspas sem fechar gera erro");
    const cc::Parsed q2 = cc::parse("echo \"escape no fim\\\"");
    Check(q2.error == "aspas sem fechar", "aspas escapada nao fecha");

    const std::string ok4096(4096, 'a');
    Check(cc::parse(ok4096).error.empty(), "linha com exatamente 4096 bytes e aceita");
    const std::string tooLong(4097, 'a');
    Check(cc::parse(tooLong).error == "linha longa demais", "linha > 4096 bytes gera erro");
  }

  {  // jsonEscape, okText e fail
    const std::string raw = std::string("a\"b\\c\nd\re\tf") + '\x01' + '\x1f';
    const std::string esc = cc::jsonEscape(raw);
    Check(esc == "a\\\"b\\\\c\\nd\\re\\tf\\u0001\\u001f", "jsonEscape escapa aspas, barra, controles e nao poe aspas");

    const cc::Result okR = cc::okText("feito", "42");
    Check(okR.ok && okR.code == "ok" && okR.text == "feito" && okR.deferFrames == 0,
          "okText preenche campos");
    Check(okR.json == "{\"ok\":true,\"code\":\"ok\",\"data\":42}", "okText gera JSON esperado");

    const cc::Result fR = cc::fail("bad_arg", "valor \"invalido\"\n");
    Check(!fR.ok && fR.code == "bad_arg" && fR.text == "valor \"invalido\"\n" && fR.deferFrames == 0,
          "fail preenche campos");
    Check(StartsWith(fR.json, "{\"ok\":false,\"code\":\"bad_arg\",\"error\":\"valor \\\"invalido\\\"\\n\"}"),
          "fail gera JSON valido com code e error escapado");
  }

  {  // Registry: add duplicado, list ordenado, argValue, execute, permissoes e excecao
    cc::Registry reg;
    Check(!reg.add(cc::Command{"", "console", "vazio", cc::Perm::Read, {}, {}}), "add rejeita nome vazio");

    cc::Command moveCmd{
        "Obj.Mover",
        "obj",
        "move objeto",
        cc::Perm::Edit,
        {cc::Arg{"nome", true, "objeto"}, cc::Arg{"x", true, "coord x"}, cc::Arg{"y", false, "coord y"}},
        [&moveCmd](const cc::Parsed& p) -> cc::Result {
          const std::string* nome = cc::argValue(moveCmd, p, "nome");
          const std::string* x = cc::argValue(moveCmd, p, "x");
          const std::string* y = cc::argValue(moveCmd, p, "y");
          const std::string out = *nome + ":" + *x + ":" + (y ? *y : "0");
          return cc::okText(out, "\"" + cc::jsonEscape(out) + "\"");
        },
    };
    Check(reg.add(moveCmd), "add comando valido");
    Check(!reg.add(cc::Command{"obj.mover", "obj", "dup", cc::Perm::Read, {}, {}}), "add rejeita duplicado por minusculas");
    Check(reg.find("OBJ.MOVER") != nullptr, "find ignora maiusculas");

    Check(reg.add(cc::Command{
              "scene.reset",
              "scene",
              "apaga cena",
              cc::Perm::Danger,
              {},
              [](const cc::Parsed&) { return cc::okText("ok"); },
          }),
          "add comando Danger");

    Check(reg.add(cc::Command{
              "boom",
              "console",
              "lanca excecao",
              cc::Perm::Read,
              {},
              [](const cc::Parsed&) -> cc::Result { throw std::runtime_error("falha simulada"); },
          }),
          "add comando que lanca excecao");

    // comentario e erro de parse no execute
    const cc::Result commentRes = reg.execute("# nada aqui");
    Check(commentRes.ok && commentRes.text.empty(), "execute comentario devolve ok sem texto");

    const cc::Result emptyRes = reg.execute("   ");
    Check(!emptyRes.ok && emptyRes.code == "parse" && emptyRes.command.empty() &&
              emptyRes.text == "linha vazia",
          "execute linha vazia devolve erro de parse");

    const cc::Result parseErr = reg.execute("obj.mover \"nao fecha");
    Check(!parseErr.ok && parseErr.code == "parse" && parseErr.command == "obj.mover",
          "execute devolve erro de parse com comando");

    // desconhecido
    const cc::Result unk = reg.execute("nao.existe 1");
    Check(!unk.ok && unk.code == "unknown" && unk.command == "nao.existe" &&
              Contains(unk.text, "comando desconhecido: nao.existe"),
          "execute comando desconhecido falha");

    // falta argumento obrigatorio
    const cc::Result miss = reg.execute("obj.mover cubo");
    Check(!miss.ok && miss.code == "missing_arg" && miss.command == "obj.mover" &&
              miss.text == "falta argumento: x",
          "execute detecta argumento obrigatorio faltando");

    // argumento nomeado que o comando nao declara (erro de digitacao) nao pode ser ignorado em silencio
    const cc::Result typo = reg.execute("obj.mover cubo 1 xx=2");
    Check(!typo.ok && typo.code == "bad_arg" && typo.command == "obj.mover" && typo.text == "argumento desconhecido: xx",
          "execute recusa argumento nomeado que o comando nao declara");

    // nome=valor preenche antes, posicionais preenchem os restantes na ordem
    const cc::Result mixed = reg.execute("obj.mover x=99 cubo 77 extra");
    Check(mixed.ok && mixed.command == "obj.mover" && mixed.text == "cubo:99:77",
          "nome=valor preenche primeiro e posicionais preenchem os que faltam");

    // permissao negada e liberada
    const cc::Result denied = reg.execute("scene.reset", cc::Perm::Edit);
    Check(!denied.ok && denied.code == "denied" && denied.command == "scene.reset" &&
              denied.text == "permissao negada: scene.reset",
          "execute nega comando Danger quando maxPerm e Edit");
    const cc::Result allowed = reg.execute("scene.reset", cc::Perm::Danger);
    Check(allowed.ok && allowed.code == "ok", "execute permite comando Danger quando maxPerm e Danger");

    // excecao vira fail
    const cc::Result ex = reg.execute("boom");
    Check(!ex.ok && ex.code == "error" && ex.command == "boom" && ex.text == "erro: falha simulada",
          "excecao no run vira fail com code error");
  }

  {  // numero: a engine guarda float; finito em double e infinito em float nao passa
    double v = 7.0;
    Check(cc::parseNum(" -2.5e3 ", v) && v == -2500.0, "parseNum aceita numero com espacos");
    Check(cc::parseNum("3.4e38", v), "parseNum aceita o maior float");
    v = 7.0;
    Check(!cc::parseNum("1e39", v) && !cc::parseNum("-1e300", v) && !cc::parseNum("inf", v) && !cc::parseNum("nan", v) && v == 7.0,
          "parseNum recusa o que nao cabe em float");
    Check(!cc::parseNum("", v) && !cc::parseNum("12x", v), "parseNum recusa vazio e lixo no fim");
  }

  {  // confirmWhy: o mesmo comando pode ou nao precisar de confirmacao, conforme o pedido
    cc::Registry reg;
    int runs = 0;
    reg.add(cc::Command{"save", "scene", "salva", cc::Perm::Edit, {cc::Arg{"name", false, ""}},
                        [&runs](const cc::Parsed&) { ++runs; return cc::okText("salvo"); },
                        [](const cc::Parsed& p) { return p.pos.empty() ? std::string() : std::string("apaga outra"); }});
    Check(reg.execute("save", cc::Perm::Edit).ok && runs == 1, "sem motivo, roda com Edit");
    const cc::Result no = reg.execute("save x", cc::Perm::Edit);
    Check(!no.ok && no.code == "denied" && runs == 1, "com motivo, Edit nao roda");
    Check(reg.execute("save x", cc::Perm::Danger).ok && runs == 2, "confirmado, roda");
    Check(cc::Registry::confirmReason(*reg.find("save"), cc::parse("save x")) == "apaga outra", "motivo exibido ao usuario");
  }

  {  // Builtins: help, echo, clear
    cc::Registry reg;
    int clearCalls = 0;
    cc::addBuiltins(reg, [&clearCalls]() { ++clearCalls; });
    reg.add(cc::Command{
        "alpha",
        "scene",
        "comando alfa",
        cc::Perm::Edit,
        {cc::Arg{"alvo", true, ""}, cc::Arg{"modo", false, ""}},
        [](const cc::Parsed&) { return cc::okText("alfa"); },
    });

    // list ordenado
    const auto all = reg.list();
    Check(all.size() == 4 && all[0]->name == "alpha" && all[1]->name == "clear" &&
              all[2]->name == "echo" && all[3]->name == "help",
          "list devolve comandos ordenados por nome");

    const cc::Result helpAll = reg.execute("help");
    Check(helpAll.ok && Contains(helpAll.text, "alpha - comando alfa\nclear - ") &&
              Contains(helpAll.json, "\"name\":\"alpha\",\"group\":\"scene\",\"help\":\"comando alfa\",\"perm\":\"edit\""),
          "help lista comandos ordenados em texto e json");

    const cc::Result helpOne = reg.execute("help alpha");
    Check(helpOne.ok && Contains(helpOne.text, "alpha <alvo> [modo] - comando alfa") &&
              Contains(helpOne.text, "edit") &&
              Contains(helpOne.json, "[{\"name\":\"alpha\""),
          "help <comando> mostra uso, ajuda e permissao");

    const cc::Result helpMissing = reg.execute("help inexistente");
    Check(!helpMissing.ok && helpMissing.code == "unknown", "help de comando desconhecido falha");

    const cc::Result echoRes = reg.execute("echo ola \"mundo cruel\" 123");
    Check(echoRes.ok && echoRes.text == "ola mundo cruel 123" &&
              echoRes.json == "{\"ok\":true,\"code\":\"ok\",\"data\":\"ola mundo cruel 123\"}",
          "echo une posicionais por espaco e coloca string no json");

    const cc::Result clearRes = reg.execute("clear");
    Check(clearRes.ok && clearRes.text.empty() && clearCalls == 1,
          "clear chama clearLog e devolve texto vazio");

    // clear com callback nulo nao quebra
    cc::Registry regNull;
    cc::addBuiltins(regNull, nullptr);
    const cc::Result clearNullRes = regNull.execute("clear");
    Check(clearNullRes.ok && clearNullRes.text.empty(), "clear com clearLog nulo devolve ok");
  }


  {  // responseJson: resposta de uma linha com id inteiro, montada a partir dos campos do Result
    const cc::Result ok = cc::okText("oi", "{\"a\":1}");
    Check(ok.dataJson == "{\"a\":1}", "okText guarda dataJson");
    Check(cc::responseJson(ok, 7) == "{\"id\":7,\"ok\":true,\"code\":\"ok\",\"data\":{\"a\":1}}",
          "responseJson de sucesso com id");
    const cc::Result bad = cc::fail("bad_arg", "valor \"x\"\nruim");
    Check(cc::responseJson(bad, -3) ==
              "{\"id\":-3,\"ok\":false,\"code\":\"bad_arg\",\"error\":\"valor \\\"x\\\"\\nruim\"}",
          "responseJson de erro com id negativo e texto escapado");
    Check(cc::responseJson(bad, std::nullopt).rfind("{\"id\":null,", 0) == 0, "responseJson sem id vira id:null");
    const cc::Result nul = cc::okText("");
    Check(cc::responseJson(nul, 1) == "{\"id\":1,\"ok\":true,\"code\":\"ok\",\"data\":null}", "dataJson padrao e null");
    Check(cc::responseJson(ok, 9223372036854775807LL).find("9223372036854775807") != std::string::npos, "id int64 maximo");
    Check(cc::responseJson(cc::okText("x", "[1,2]"), 2).find('\n') == std::string::npos, "resposta nao tem quebra de linha");
  }

  {  // deferKey fica no Result (o executor usa para cancelar/concluir)
    cc::Result r = cc::okText("x");
    Check(r.deferKey.empty() && r.deferFrames == 0, "deferKey e deferFrames vazios por padrao");
  }

  std::printf("%s\n", gFailures == 0 ? "ConsoleCmd OK" : "ConsoleCmd FALHOU");
  return gFailures == 0 ? 0 : 1;
}
