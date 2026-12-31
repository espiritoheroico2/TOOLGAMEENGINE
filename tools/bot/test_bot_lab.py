#!/usr/bin/env python3
"""Confere o laboratorio do mge_bot: laco infinito, memoria sem fim, processo filho, queda, vazamento e virus. Precisa do MSVC."""
from __future__ import annotations

from concurrent.futures import ThreadPoolExecutor
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TARGET = "engine/render/include/tool/render/shadow_changes.hpp"
VIRUS = ["virus", TARGET, "--teste", "tests/test_shadow_changes.cpp", "--troca"]
SAMPLES = {
    "laco.py": ("while True: pass", ["--tempo", "2"], "TEMPO"),
    "ram.py": ("a=[]\nwhile True: a.append(bytearray(8<<20))", ["--ram", "256"], "MEMORIA"),
    "filho.py": ("import subprocess,sys\nsubprocess.Popen([sys.executable,'-c','while True: pass'])\nprint('ok')", [], "OK"),
    "ok.py": ("print('ok')", [], "OK"),
    "vaza.cpp": ("int main() { int* p = new int[1000]; p[0] = 1; return p[0] - 1; }", ["--vazamento"], "VAZOU"),
    "limpo.cpp": ("int main() { int* p = new int[10]; delete[] p; }", ["--vazamento"], "OK"),
    "fora.cpp": ("int main(int c, char**) { int* p = new int[4]; p[3 + c] = 1; int r = p[0]; delete[] p; return r * 0; }", [], "FALHOU"),
}


def bot(*args: str) -> tuple[int, str]:
    r = subprocess.run([sys.executable, str(ROOT / "tools/bot/mge_bot.py"), *args], cwd=ROOT, capture_output=True, text=True,
                       encoding="utf-8", errors="replace", timeout=300)
    return r.returncode, r.stdout + r.stderr


def main() -> int:
    fails: list[str] = []
    before = hashlib.sha256((ROOT / TARGET).read_bytes()).hexdigest()
    with tempfile.TemporaryDirectory(prefix="mge_lab_teste_") as tmp, ThreadPoolExecutor(max_workers=4) as pool:
        jobs = {}
        for name, (code, flags, want) in SAMPLES.items():
            (Path(tmp) / name).write_text(code, encoding="utf-8")
            jobs[name] = (pool.submit(bot, "lab", str(Path(tmp) / name), *flags), f"lab: {want} ")
        jobs["virus que o teste pega"] = (pool.submit(bot, *VIRUS, "if (seen < base_) return true;", "--por", ""), "VIRUS PEGO")
        jobs["virus sem efeito"] = (pool.submit(bot, *VIRUS, "kMax = 4096", "--por", "kMax = 4095"), "VIRUS SOBREVIVEU")
        jobs["trecho que nao existe"] = (pool.submit(bot, *VIRUS, "isto nao existe", "--por", "x"), "aparece 0 vezes")
        for name, (fut, want) in jobs.items():
            out = fut.result()[1]
            if want not in out:
                fails.append(name)
                print(f"FALHA: {name}: esperava '{want}'\n{out[-600:]}")
    if hashlib.sha256((ROOT / TARGET).read_bytes()).hexdigest() != before:
        fails.append("o arquivo do projeto mudou")
    print(f"test_bot_lab: {len(jobs)} casos, {len(fails)} falhas")
    return 1 if fails else 0


if __name__ == "__main__":
    raise SystemExit(main())
