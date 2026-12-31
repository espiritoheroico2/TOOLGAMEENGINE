#!/usr/bin/env python3
"""Confere se a RESPOSTA do mge_bot e verdadeira (test_mge_bot.py so confere que os comandos rodam). Sem rede."""
import json
import argparse
import contextlib
import io
import pathlib
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import mge_bot as bot
import bot_arch
import bot_audit
import bot_code

ROOT = bot.ROOT
FAILS = []


def run(*argv):
    out = io.StringIO()
    with contextlib.redirect_stdout(out), contextlib.redirect_stderr(out):
        rc = bot.main(list(argv))
    return rc, out.getvalue()


def check(name, ok, detail=""):
    if not ok:
        FAILS.append(name)
    print(f"[{'OK' if ok else 'FALHOU'}] {name}" + ("" if ok else f": {str(detail)[:200]}"))


def git_grep(pattern, *paths):
    p = subprocess.run(["git", "grep", "--untracked", "-nE", pattern, "--", *paths], cwd=ROOT, capture_output=True, text=True,
                       encoding="utf-8", errors="replace")
    return p.stdout.splitlines()


@contextlib.contextmanager
def planted(files):
    """Troca a raiz do bot por uma pasta temporaria: nada e escrito no projeto."""
    mods = [m for m in list(sys.modules.values()) if getattr(m, "ROOT", None) == ROOT and m.__name__ != __name__ and hasattr(m, "__file__")]
    with tempfile.TemporaryDirectory() as t:
        base = pathlib.Path(t).resolve()
        for rel, text in files.items():
            (base / rel).parent.mkdir(parents=True, exist_ok=True)
            (base / rel).write_text(text, encoding="utf-8")
        try:
            for m in mods:
                m.ROOT = base
            yield base
        finally:
            for m in mods:
                m.ROOT = ROOT


def test_real():
    for lib, name in (("LightPrism", "ShadowAtlas"), ("PrincipiaSound", "Mixer")):
        check(f"api acha {name} em {lib}", f"third_party/{lib}/" in run("api", name)[1])
        check(f"symbols acha {name} em {lib}", f"third_party/{lib}/" in run("symbols", name)[1])
    out = run("symbols", "GpuRenderer")[1]
    check("symbols GpuRenderer e a classe, nao o tipo aninhado", "gpu_renderer.hpp:" in out, out)
    total = len(git_grep(r"[sS]etLighting", "engine", "apps", "tests", "third_party/*.cpp", "third_party/*.hpp", "docs/*.md"))
    out = run("context", "setLighting", "--limit", "3")[1]
    shown = sum(int(n) for n in re.findall(r"=== \w+ \((\d+)", out))
    check("context mostra o total, nao o limite", shown >= total * 0.9, f"{shown} de {total}")
    check("context acha a definicao de funcao", "=== Definicoes (0" not in out, out[:200])
    truth = {ln.split(":")[0] for ln in git_grep(r'#include\s*[<"](tool/render/)?gpu_renderer\.hpp', "engine", "apps", "tests")}
    out = run("deps", "gpu_renderer.hpp")[1]
    check("deps fan-in igual ao git grep", f"fan-in={len(truth)} " in out, f"verdade {len(truth)}; {out[:120]}")


def test_planted():
    caller = "void a() {\n  alvo();\n}\nvoid b() {\n  alvo();\n}\nvoid Tipo::c(int x,\n             int y) {\n  // alvo() em comentario\n  if (x) {\n    alvo();\n  }\n}\n"
    files = {"engine/m/include/tool/m/a.hpp": "#pragma once\nvoid alvo();\nstruct Base {};\nstruct Fim final : Base {\n  int campo;\n};\nclass Antes;\nclass Antes {\n public:\n  int z;\n};\n",
             "engine/m/src/a.cpp": '#include <tool/m/a.hpp>\nvoid alvo() {\n}\n', "apps/editor/b.cpp": caller}
    with planted(files):
        out = run("corda", "alvo", "--depth", "1")[1]
        check("corda acha os tres chamadores do mesmo arquivo", all(f"{f} -> alvo" in out for f in ("a", "b", "Tipo::c")), out)
        check("corda ignora definicao, declaracao e comentario", "(3 elos)" in out and "<global>" not in out, out)
        check("deps enxerga include com <>", "fan-in=1" in run("deps", "a.hpp")[1], run("deps", "a.hpp")[1])
        check("symbols acha tipo final com base", "campo" in run("symbols", "Fim")[1], run("symbols", "Fim")[1])
        out = run("api", "Antes")[1]
        check("api mostra o tipo, nao a declaracao adiantada", "int z" in out and out.count("---") == 2, out)
    big = "struct Grande {\n" + "".join(f"  int c{i};\n" for i in range(300)) + "};\n"
    with planted({"engine/m/g.hpp": big}):
        out = run("symbols", "Grande")[1]
        check("symbols avisa o que cortou", "255" in out and "c0;" in out, out[-120:])
    with planted({"docs/a.md": "[x](file:///c:/fora/b.md)\n[y](com%20espaco.md)\n", "docs/com espaco.md": "ok"}):
        out = "\n".join(bot_audit._collect_md_broken_links())
        check("sync-docs decodifica %20", "com%20espaco" not in out, out)
        check("sync-docs acusa caminho absoluto do computador", "file:///" in out and "absoluto" in out, out)


def test_debt():
    # O arquivo sai da propria lista de dividas: um nome fixo quebrava o teste (e a CI) no dia em que a divida era paga.
    known = json.loads((ROOT / "tools/leis/lawandorder.json").read_text(encoding="utf-8"))["debt"]["34"]
    old = next(k.split("::")[0] for k in sorted(known) if k.startswith("third_party/SpriteUi/src/"))
    rc, out = run("precheck", old)
    check("precheck nao reprova divida antiga e avisa dela", rc == 0 and "divida antiga" in out, out)
    p = ROOT / "apps/editor/_bot_truth_tmp.cpp"
    p.write_text("void enorme() {\n" + "  x();\n" * 90 + "}\n", encoding="utf-8")
    try:
        rc, out = run("precheck", p.relative_to(ROOT).as_posix())
        check("precheck reprova funcao nova acima do limite", rc == 1 and "enorme" in out, out)
        check("arquivo novo entra no diff-check e no diff-audit", p.relative_to(ROOT).as_posix() in bot_code._changed_files("HEAD")
              and p in bot_audit._collect_diff_targets([]))
    finally:
        p.unlink()


if __name__ == "__main__":
    test_real()
    test_planted()
    test_debt()
    print(f"test_bot_truth: {len(FAILS)} falhas")
    sys.exit(1 if FAILS else 0)
