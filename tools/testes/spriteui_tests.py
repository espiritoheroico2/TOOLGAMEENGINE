#!/usr/bin/env python3
"""Compila a SpriteUI a parte e roda os testes dela. O build da engine desliga esses testes (cmake/Dependencies.cmake).

Uso: python tools/testes/spriteui_tests.py [pasta-da-SpriteUI] [pasta-de-build]
O `run_tests.py --completo` chama este script. A pasta de build padrao fica em out/ (fora do Git).
"""
import pathlib, re, subprocess, sys

RAIZ = pathlib.Path(__file__).resolve().parents[2]
MINIMO = 47   # testes registrados em 24/12/2026; menos que isso = teste perdido


def rodar(fonte, build):
    """Devolve (deu_certo, resumo)."""
    build.mkdir(parents=True, exist_ok=True)
    log = build / "testes.log"
    passos = [
        ["cmake", "-S", str(fonte), "-B", str(build), "-DSPRITEUI_BUILD_TESTS=ON", "-DSPRITEUI_WITH_TEXT_STB=ON",
         "-DSPRITEUI_BUILD_EXAMPLES=OFF", "-DSPRITEUI_BUILD_SDL3_ADAPTER=OFF"],
        ["cmake", "--build", str(build), "--config", "Release", "--parallel", "5"],
        ["ctest", "--test-dir", str(build), "-C", "Release", "-j", "3", "--timeout", "200", "--output-on-failure"],
    ]
    with open(log, "wb") as f:
        for p in passos:
            rc = subprocess.run(p, stdout=f, stderr=subprocess.STDOUT).returncode
            if rc != 0 and p[0] == "cmake":
                return False, f"{p[1]} saiu com {rc}; log: {log}"
    # Com tudo certo, o ctest novo escreve so "100% tests passed out of N"; o antigo, "0 tests failed out of N".
    achado = re.search(r"tests passed(?:, (\d+) tests failed)? out of (\d+)", log.read_text(encoding="utf-8", errors="replace"))
    if not achado:
        return False, f"ctest sem resumo; log: {log}"
    falhas, total = (int(x or 0) for x in achado.groups())
    if total < MINIMO:
        return False, f"{total} testes, esperados {MINIMO} ou mais; log: {log}"
    return falhas == 0 and rc == 0, f"{total - falhas} de {total}" + (f"; log: {log}" if falhas or rc else "")


if __name__ == "__main__":
    fonte = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else RAIZ / "third_party" / "SpriteUi").resolve()
    build = pathlib.Path(sys.argv[2] if len(sys.argv) > 2 else RAIZ / "out" / "spriteui_testes").resolve()
    ok, resumo = rodar(fonte, build)
    print(f"SpriteUI: {'ok' if ok else 'FALHA'} ({resumo})")
    sys.exit(0 if ok else 1)
