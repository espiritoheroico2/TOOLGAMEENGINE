#!/usr/bin/env python3
"""Confere no codigo as leis de docs/140_LEIS_DE_ENGENHARIA.md que uma maquina consegue medir.

Lei 13  arquivo com mais de 1.200 linhas          Lei 15/18/27  camadas e donos do Diligent e do SDL
Lei 32  TODO/FIXME sem responsavel e data valida   Lei 36  new/delete cru     Lei 136  excecao engolida
A divida que ja existia fica em baseline.json e so pode diminuir: caso novo ou maior reprova.

Uso: python3 tools/leis/check_laws.py                (sai com 1 se alguma lei piorou)
     python3 tools/leis/check_laws.py --baseline     (grava a queda; recusa aumento)
     python3 tools/leis/check_laws.py --self-test    (prova que cada regra reprova o que deve)
"""
import datetime, json, pathlib, re, sys, tempfile

ROOT = pathlib.Path(__file__).resolve().parents[2]
BASELINE = pathlib.Path(__file__).with_name("baseline.json")
MAX_LINES = 1200
DIRS = ["engine", "apps", "tests", "tools", "assets/shaders", "third_party/LightPrism", "third_party/Newtoon",
        "third_party/PrincipiaSound", "third_party/SpriteUi"]
CODE = {".hpp", ".cpp", ".h", ".hlsl", ".hlsli", ".py"}
CPP = {".hpp", ".cpp", ".h"}
FOREIGN = {"third_party", "external", "vendor", "extern", "build", "out", "__pycache__"}  # codigo que nao e nosso
# Um modulo so inclui modulos de numero menor. Modulo novo precisa entrar aqui.
LAYER = {"core": 0, "canvas": 1, "debug": 1, "input": 1, "math": 1, "physics": 1, "particles": 1, "sprite": 1,
         "ecs": 2, "events": 2, "rhi": 2, "mod": 2, "narrative": 2, "net": 2, "pack": 2, "platform": 2, "audio": 2,
         "anim": 2, "fidelityfx": 2, "scene": 3, "ai": 3, "particles_ecs": 3, "rhi_diligent": 3, "render": 4, "assets": 5}
BACKENDS = {"Diligent": re.compile(r"\bDiligent::|#include\s*[<\"](?:Diligent|Graphics/)"), "SDL": re.compile(r"#include\s*[<\"]SDL3/")}
BACKEND_OWNER = {"Diligent": {"rhi_diligent"}, "SDL": {"platform"}}
REPORTS = re.compile(r"report|fault|fail|throw|current_exception|rethrow|fprintf|error|log(Warn|Error)", re.I)
# "TODO" tambem e palavra em portugues ("todo texel"): so conta com sinal, fim de linha ou verbo depois.
TODO = re.compile(r"(?://|#|/\*).*\b(?:(?:FIXME|HACK)\b|TODO(?:\s*[:(]|\s*$|\s+\w+[aei]r\b))")
TODO_OK = re.compile(r"\b(?:TODO|FIXME|HACK)\([\w.-]+\):.*ate (\d{4}-\d{2}-\d{2})")


def strip(src):
    """Troca comentarios e textos por espaco, mantendo as linhas."""
    pat = re.compile(r'R"([^(\s]*)\(.*?\)\1"|//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|(?<![0-9a-fA-F])\'(?:\\.|[^\'\\\n])+\'', re.S)
    return pat.sub(lambda m: re.sub(r"[^\n]", " ", m.group()), src)


def body(src, start):
    """Texto entre a primeira chave depois de start e a que a fecha."""
    i = src.find("{", start)
    depth = 0
    for j in range(i, len(src)):
        depth += (src[j] == "{") - (src[j] == "}")
        if depth == 0:
            return src[i + 1:j]
    return src[i + 1:]


def scan(root, today):
    """Devolve {lei: {chave: quantidade}}."""
    out = {k: {} for k in ("13", "15", "32", "36", "136")}

    def add(law, key):
        out[law][key] = out[law].get(key, 0) + 1

    for d in DIRS:
        base = root / d
        for f in sorted(base.rglob("*")):
            if f.suffix not in CODE or FOREIGN & set(f.relative_to(base).parts[:-1]) or not f.is_file():
                continue
            rel = f.relative_to(root).as_posix()
            src = f.read_text(encoding="utf-8", errors="replace")
            lines = src.count("\n") + (not src.endswith("\n"))
            if lines > MAX_LINES:
                out["13"][rel] = lines
            if rel.startswith("tools/leis/"):
                continue
            for line in src.splitlines():
                if TODO.search(line):
                    ok = TODO_OK.search(line)
                    if not ok or ok.group(1) < today:
                        add("32", rel)
            if f.suffix not in CPP:
                continue
            code = strip(src)
            for m in re.finditer(r"(?<!reset\()\bnew\s+[A-Za-z_:]|(?<!operator\s)\bdelete\b\s*(?:\[\s*\]\s*)?[A-Za-z_(*]", code):
                add("36", rel)
            if "tests" in f.parts:
                continue
            for m in re.finditer(r"\bcatch\s*\([^)]*\)\s*\{", code):
                text = body(code, m.start())
                if not text.strip() or ("..." in m.group() and not REPORTS.search(text)):
                    add("136", rel)
            if d == "engine":  # camadas
                mod = f.relative_to(base).parts[0]
                for inc in set(re.findall(r'#include\s*[<"]tool/(\w+)', src)) - {mod}:
                    if inc in LAYER and LAYER[inc] >= LAYER.get(mod, -1):
                        add("15", f"{mod} -> {inc}")
                if mod not in LAYER:
                    add("15", f"{mod}: modulo sem camada definida")
                if re.search(r'#include\s*[<"][^>"]*(?:apps/|editor/)', src):
                    add("15", f"{mod} -> editor")
                for name, pat in BACKENDS.items():
                    if mod not in BACKEND_OWNER[name] and pat.search(src):
                        add("15", f"{mod} -> {name}")
    return out


def worse(now, base):
    return [f"Lei {law}: {key} = {n} (permitido {base.get(law, {}).get(key, 0)})"
            for law, items in now.items() for key, n in items.items() if n > base.get(law, {}).get(key, 0)]


def self_test():
    today = "2026-12-23"
    cases = [  # (lei, caminho, conteudo, deve reprovar)
        ("13", "engine/core/a.hpp", "x\n" * 1201, True), ("13", "engine/core/a.hpp", "x\n" * 1200, False),
        ("15", "engine/core/a.hpp", "#include <tool/render/x.hpp>\n", True), ("15", "engine/render/a.hpp", "#include <tool/core/x.hpp>\n", False),
        ("15", "engine/ecs/a.hpp", "#include <SDL3/SDL.h>\n", True), ("15", "engine/render/a.hpp", "Diligent::IBuffer* b;\n", True),
        ("15", "engine/novo/a.hpp", "int a;\n", True),
        ("32", "apps/a.cpp", "// TODO arrumar\n", True), ("32", "apps/a.cpp", "// TODO(joao): arrumar ate 2027-01-10\n", False),
        ("32", "apps/a.cpp", "// TODO(joao): arrumar ate 2026-12-01\n", True), ("32", "apps/a.cpp", "// andando TODO quadro\n", False),
        ("36", "apps/a.cpp", "auto* p = new Foo();\n", True), ("36", "apps/a.cpp", "delete p;\n", True),
        ("36", "apps/a.cpp", '// new Foo\nauto s = "delete p";\nFoo(const Foo&) = delete;\n', False),
        ("36", "apps/a.cpp", "deleteAsset(ed); s.reset(new Foo(1));\nvoid operator delete(void* p) noexcept;\n", False), ("32", "apps/a.cpp", "// TODO texel tem oclusor\n", False),
        ("136", "tests/a.cpp", "try { f(); } catch (const E&) {}\n", False),
        ("136", "apps/a.cpp", "try { f(); } catch (const E& e) {\n // nada\n}\n", True),
        ("136", "apps/a.cpp", "try { f(); } catch (...) { return 0; }\n", True),
        ("136", "apps/a.cpp", "try { f(); } catch (...) { report(\"x\"); }\n", False)]
    bad = 0
    for law, path, text, expect in cases:
        with tempfile.TemporaryDirectory() as t:
            f = pathlib.Path(t) / path
            f.parent.mkdir(parents=True)
            f.write_text(text, encoding="utf-8")
            got = bool(worse(scan(pathlib.Path(t), today), {})) and bool(scan(pathlib.Path(t), today)[law])
        if got != expect:
            bad += 1
            print(f"FALHOU: lei {law}, {text[:50]!r}: esperado {expect}, veio {got}")
    if worse({"13": {"a": 1300}}, {"13": {"a": 1300}}) or not worse({"13": {"a": 1301}}, {"13": {"a": 1300}}):
        bad += 1
        print("FALHOU: comparacao com a linha de base")
    print(f"{len(cases) + 1} casos, {bad} falhas")
    return bad


def main():
    if "--self-test" in sys.argv:
        return 1 if self_test() else 0
    now = scan(ROOT, datetime.date.today().isoformat())
    base = json.loads(BASELINE.read_text(encoding="utf-8")) if BASELINE.exists() else None
    if base is None and "--baseline" not in sys.argv:
        print("Sem baseline.json: rode com --baseline")
        return 1
    problems = worse(now, base) if base is not None else []
    for p in problems:
        print("REPROVA:", p)
    if "--baseline" in sys.argv and not problems:
        BASELINE.write_text(json.dumps(now, indent=1, sort_keys=True) + "\n", encoding="utf-8", newline="\n")
        print("Linha de base gravada")
    total = {law: len(items) for law, items in now.items()}
    print("Divida conhecida (lei: casos):", ", ".join(f"{k}: {v}" for k, v in total.items()), "| pioras:", len(problems))
    return 1 if problems else 0


if __name__ == "__main__":
    sys.exit(main())
