#!/usr/bin/env python3
"""Mede a divida do codigo com as 140 leis e escreve docs/referencia/LAWANDORDER.md.

Uso: python tools/leis/lawandorder.py              (mede, grava o documento e a linha de base; recusa aumento de divida)
     python tools/leis/lawandorder.py --accept     (idem, aceitando aumento: so com o motivo escrito no documento)
     python tools/leis/lawandorder.py --check      (nao grava; sai com 1 se alguma funcao nova ou maior passou do limite)
     python tools/leis/lawandorder.py --file X     (so o que falta num arquivo ou pasta)
     python tools/leis/lawandorder.py --self-test
shortcut: complexidade contada por palavras (if, for, while, case, catch, &&, ||, ?), sem compilar; serve para ordenar, nao e medida exata.
"""
import collections, datetime, json, pathlib, re, sys

sys.path.insert(0, str(pathlib.Path(__file__).parent))
import check_laws as cl
import function_lines as fl

ROOT = cl.ROOT
DOC = ROOT / "docs/referencia/LAWANDORDER.md"
CONF = ROOT / "docs/referencia/CONFORMIDADE_LEIS.md"
BASE = pathlib.Path(__file__).with_name("lawandorder.json")
BEGIN, END = "<!-- numeros: inicio -->", "<!-- numeros: fim -->"
MAX_FN, MAX_CC = 80, 15
BRANCH = re.compile(r"\b(?:if|for|while|case|catch)\b|&&|\|\||\?")
LEVELS = ("Gravíssimo", "Grave", "Leve")


def is_test(rel):
    return bool(re.search(r"(^|/)(tests?|fuzz|bench)(/|$)|selftest|gpu_test|_test\b", rel))


def level(lines, cc):
    return LEVELS[0] if lines > 200 or cc > 50 else LEVELS[1] if lines > 120 or cc > 30 else LEVELS[2]


def functions(rel, src):
    """(chave, linha, linhas, complexidade) de cada funcao; nome repetido no arquivo ganha #2, #3."""
    text = fl.NOISE.sub(fl.blank, src.replace("\r\n", "\n")).split("\n")
    seen = collections.Counter()
    for name, line, size in fl.functions(src):
        seen[name] += 1
        key = f"{rel}::{name}" + (f"#{seen[name]}" if seen[name] > 1 else "")
        yield key, line, size, 1 + len(BRANCH.findall("\n".join(text[line - 1:line - 1 + size])))


def measure(root):
    fns, files = [], {}
    for d in cl.DIRS:
        base = root / d
        for f in sorted(base.rglob("*")):
            if f.suffix not in cl.CPP or cl.FOREIGN & set(f.relative_to(base).parts[:-1]) or not f.is_file():
                continue
            rel = f.relative_to(root).as_posix()
            src = f.read_text(encoding="utf-8", errors="replace")
            files[rel] = src.count("\n") + (not src.endswith("\n"))
            fns += [(rel, *x) for x in functions(rel, src)]
    return files, fns


def debt(fns):
    return {"34": {k: n for _, k, _, n, _ in fns if n > MAX_FN}, "35": {k: c for _, k, _, _, c in fns if c > MAX_CC}}


def link(rel, line=None):
    return f"[`{rel}`](../../{rel.replace(' ', '%20')}{f'#L{line}' if line else ''})"


def pct(a, b):
    return f"{100 * a / max(b, 1):.1f}".replace(".", ",") + "%"


def laws_by_reading():
    rows = re.findall(r"^\| (\d+) \| (.+?) \| ([^|]+?) \| (.*) \|\s*$", CONF.read_text(encoding="utf-8"), re.M)
    return [(int(n), t, s) for n, t, s, _ in rows]


def report(files, fns, auto, history):
    prod = [x for x in fns if not is_test(x[0])]
    bad = sorted((x for x in fns if x[3] > MAX_FN or x[4] > MAX_CC), key=lambda x: (-max(x[3] / MAX_FN, x[4] / MAX_CC), x[1]))
    pbad = [x for x in bad if not is_test(x[0])]
    count = collections.Counter(level(x[3], x[4]) for x in pbad)
    big = [x for x in prod if x[3] > MAX_FN]
    cplx = [x for x in prod if x[4] > MAX_CC]
    laws = laws_by_reading()
    states = collections.Counter(s.replace(" (automático)", "") for n, _, s in laws if n <= 100)
    out = [BEGIN, "", "## Placar", "", "| Medida | Valor |", "|---|---:|",
           f"| Funções de produção medidas | {len(prod)} |",
           f"| **Dentro dos dois limites** | **{len(prod) - len(pbad)}** ({pct(len(prod) - len(pbad), len(prod))}) |",
           f"| **Funções de produção em dívida** | **{len(pbad)}** |",
           *[f"| {n} | {count[n]} |" for n in LEVELS],
           f"| Funções de teste em dívida (fora da conta acima) | {len(bad) - len(pbad)} |", "",
           "| Lei | O que mede | Produção | Testes |", "|---:|---|---:|---:|"]
    t = lambda law: sum(is_test(k) for k in auto[law])
    out += [f"| 13 | Arquivo com mais de 1.200 linhas | {len(auto['13']) - t('13')} | {t('13')} |",
            f"| 34 | Função com mais de {MAX_FN} linhas | {len(big)} | {sum(x[3] > MAX_FN for x in fns) - len(big)} |",
            f"| 35 | Função com complexidade acima de {MAX_CC} | {len(cplx)} | {sum(x[4] > MAX_CC for x in fns) - len(cplx)} |"]
    for law, name in (("15", "Camada de baixo que inclui a de cima"), ("32", "TODO sem responsável e data"),
                      ("36", "`new` ou `delete` cru"), ("136", "Exceção engolida")):
        out.append(f"| {law} | {name} | {len(auto[law]) - t(law)} | {t(law)} |")
    out += ["", "## Leis conferidas por leitura", "",
            "Contagem das leis obrigatórias (1 a 100), tirada de [CONFORMIDADE_LEIS](CONFORMIDADE_LEIS.md).", "",
            "| Situação | Leis |", "|---|---:|", *[f"| {s} | {n} |" for s, n in states.most_common()], "",
            "**Não cumpre hoje:** " + "; ".join(f"{n}" for n, _, s in laws if s == "Não cumpre") + ".", "",
            "## Evolução", "", "| Data | Funções em dívida | Gravíssimas | Graves | Leves | Arquivos > 1.200 |", "|---|---:|---:|---:|---:|---:|"]
    history[datetime.date.today().isoformat()] = [len(pbad), *[count[n] for n in LEVELS], len(auto["13"]) - t("13")]
    out += [f"| {d} | " + " | ".join(map(str, v)) + " |" for d, v in sorted(history.items(), reverse=True)]
    per = collections.defaultdict(collections.Counter)
    for x in pbad:
        per[x[0]][level(x[3], x[4])] += 1
    order = sorted(per.items(), key=lambda g: (-g[1][LEVELS[0]], -g[1][LEVELS[1]], -g[1][LEVELS[2]], g[0]))
    out += ["", "## Arquivos de produção, do pior para o melhor", "", "| Arquivo | Linhas | Gravíssimas | Graves | Leves |", "|---|---:|---:|---:|---:|",
            *[f"| {link(f)} | {files[f]} | " + " | ".join(str(c[n]) for n in LEVELS) + " |" for f, c in order[:40]],
            f"\nMostrados os 40 piores de {len(order)}. O resto sai com `--file`." if len(order) > 40 else ""]
    for n in LEVELS[:2]:
        out += ["", f"## Funções de produção: {n.lower()}", "", "| Função | Arquivo | Linhas | Complexidade |", "|---|---|---:|---:|",
                *[f"| `{k.split('::', 1)[1]}` | {link(rel, line)} | {size} | {cc} |" for rel, k, line, size, cc in pbad if level(size, cc) == n]]
    return "\n".join(out + ["", END])


def self_test():
    src = "void a() {\n" + "  x();\n" * 80 + "}\nvoid b(int v) {\n" + "  if (v && v) x();\n" * 8 + "}\nvoid c() { x(); }\n"
    got = {k: (n, c) for k, _, n, c in functions("a.cpp", src)}
    assert got == {"a.cpp::a": (82, 1), "a.cpp::b": (10, 17), "a.cpp::c": (1, 1)}, got
    assert (level(81, 1), level(121, 1), level(10, 31), level(201, 1), level(10, 51)) == ("Leve", "Grave", "Grave", "Gravíssimo", "Gravíssimo")
    old = {"34": {"a.cpp::a": 82}, "35": {}}
    assert cl.worse({"34": {"a.cpp::a": 83}, "35": {}}, old) and cl.worse({"34": {}, "35": {"a.cpp::n": 16}}, old) and not cl.worse(old, old)
    assert is_test("apps/editor/selftest_rt.cpp") and is_test("tests/a.cpp") and not is_test("apps/editor/editor_play.cpp")
    print("OK: lawandorder")


def main(argv):
    if "--self-test" in argv:
        return self_test() or 0
    files, fns = measure(ROOT)
    if "--file" in argv:
        want = argv[argv.index("--file") + 1].replace("\\", "/")
        for rel, k, line, size, cc in fns:
            if rel.startswith(want) and (size > MAX_FN or cc > MAX_CC):
                print(f"{rel}:{line}: {k.split('::', 1)[1]} linhas {size} complexidade {cc} ({level(size, cc)})")
        return 0
    saved = json.loads(BASE.read_text(encoding="utf-8")) if BASE.exists() else None
    now = debt(fns)
    problems = cl.worse(now, saved["debt"]) if saved else []
    for p in problems:
        print("PIOROU:", p)
    if "--check" in argv:
        print(f"Leis 34 e 35: {len(set(now['34']) | set(now['35']))} funcoes em divida | pioras: {len(problems)}")
        return 1 if problems or not saved else 0
    if problems and "--accept" not in argv:
        return 1
    history = saved["history"] if saved else {}
    text = DOC.read_text(encoding="utf-8")
    fresh = report(files, fns, cl.scan(ROOT, datetime.date.today().isoformat()), history)
    DOC.write_text(text[:text.index(BEGIN)] + fresh + text[text.index(END) + len(END):], encoding="utf-8", newline="\n")
    BASE.write_text(json.dumps({"debt": now, "history": history}, indent=0, sort_keys=True, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")
    print("LAWANDORDER.md:", *history[max(history)])
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
