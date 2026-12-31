#!/usr/bin/env python3
"""Confere a leitura economica do mge_bot (outline, show, changed, log e corda sem testes). Sem rede e sem build."""
from __future__ import annotations

from pathlib import Path
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parent))
import bot_read  # noqa: E402
from bot_files import CPP_EXTS, ROOT, code_roots, functions, is_test, iter_files  # noqa: E402

FAILS: list[str] = []


def check(ok: bool, what: str) -> None:
    if not ok:
        FAILS.append(what)
        print(f"FALHA: {what}")


def bot(*args: str) -> tuple[int, str]:
    r = subprocess.run([sys.executable, str(ROOT / "tools/bot/mge_bot.py"), *args], cwd=ROOT, capture_output=True, text=True,
                       encoding="utf-8", errors="replace")
    return r.returncode, r.stdout + r.stderr


def sample() -> tuple[Path, str, int, int]:
    """Uma funcao de verdade, com nome unico: o teste nao depende de nome fixo que alguem pode mudar."""
    seen: dict[str, list[tuple[Path, int, int]]] = {}
    for p in iter_files(code_roots("apps"), CPP_EXTS):
        if not is_test(p.relative_to(ROOT).as_posix()):
            for name, a, b in functions(bot_read._read(p))[1]:
                seen.setdefault(name.split("::")[-1], []).append((p, a, b))
    name, (where,) = next((n, w) for n, w in seen.items() if len(w) == 1 and 8 <= w[0][2] - w[0][1] <= 30 and len(n) > 12)
    return where[0], name, where[1], where[2]


def check_code_reading() -> None:
    path, name, first, last = sample()
    source = bot_read._read(path).split("\n")
    code, out = bot("show", f"{name}@{path.relative_to(ROOT).as_posix()}")
    check(code == 0 and all(bot_read._clip(source[i - 1]) in out for i in range(first, last + 1)), f"show traz o corpo inteiro de {name}")
    check(len(out) < len("\n".join(source)) + 2000 and out.count("\n") <= last - first + 25, "show traz so a funcao")
    code, out = bot("show", name, "--max", "3")
    check("use --max" in out, "show avisa quando corta")
    code, out = bot("show", "nomeQueNaoExisteXyz")
    check(code == 1 and "sem definicao" in out, "show de nome errado falha e diz por que")
    code, out = bot("outline", path.relative_to(ROOT).as_posix(), "--find", name)
    check(code == 0 and f"{first}-{last} {name}" in out.replace(f"{name.split('::')[0]}::", ""), "outline da a faixa certa") if "::" not in name else None
    code, out = bot("outline", "nao_existe.cpp")
    check(code == 1, "outline de arquivo errado falha")
    code, out = bot("corda", "startPlay", "--depth", "1")
    check(code == 0 and "selftest_" not in out.split("testes:")[0] and "testes:" in out, "corda resume os testes")


def check_changed_lines() -> None:
    diff = "--- a/x.cpp\n+++ b/x.cpp\n@@ -3,0 +4,2 @@ f()\n+a\n+b\n@@ -9 +11,0 @@\n-c\n--- a/y.cpp\n+++ /dev/null\n@@ -1,2 +0,0 @@\n-a\n-b\n"
    check(bot_read._changed_lines(diff) == {"x.cpp": [4, 5, 11]}, "changed conta linhas novas, apagadas e pula arquivo removido")


def check_log() -> None:
    twice = r"C:\a\EXPERIMENTAL\apps\x.cpp(3,1): error C2039: 'y' [C:\a\x.vcxproj]"
    bad, totals, n = bot_read.summarize_log(f"compilando\n{twice}\n{twice}\nbuild rc 1 18:00\n", 20)
    check(n == 1 and bad == ["apps\\x.cpp(3,1): error C2039: 'y'  (x2)"] and totals == ["build rc 1 18:00"], "log junta erro repetido e encurta o caminho")
    bad, totals, n = bot_read.summarize_log("[ OK ] a\n11 testes, 0 falhas\n100% tests passed, 0 tests failed out of 9\n", 20)
    check(n == 0 and len(totals) == 2, "log sem falha mostra so os totais")
    for line in ("[ FALHOU ] cena", "2/9 Test #2: tool_tests ...***Exception: SegFault", "Traceback (most recent call last):", "LINK : fatal error LNK1181: x"):
        check(bot_read.summarize_log(line, 20)[2] == 1, f"log acha a falha: {line}")
    with tempfile.TemporaryDirectory() as folder:
        cut = Path(folder) / "cortado.log"
        cut.write_text("compilando a.cpp\n", encoding="utf-8")
        check("AVISO" in bot("log", str(cut))[1], "log incompleto nao parece sucesso")
        check(bot("log", str(Path(folder) / "nada.log"))[0] == 2, "log que nao existe da erro")


def main() -> int:
    check_changed_lines()
    check_log()
    check_code_reading()
    print(f"test_bot_read: {len(FAILS)} falhas")
    return 1 if FAILS else 0


if __name__ == "__main__":
    raise SystemExit(main())
