#!/usr/bin/env python3
"""Conta as funcoes de botao proprias de cada janela do editor (processo 125). O numero so pode cair.

A regra de posicao do botao mora na SpriteUI (Widgets/ButtonRow.hpp). Funcao nova de botao num painel e recusada.
Uso: check_buttons.py            confere contra a linha de base
     check_buttons.py --accept   grava a linha de base (so aceita numero menor)
"""
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
BASE = Path(__file__).with_name("check_buttons_base.json")
# Definicao (termina em '{') de funcao cujo nome acaba em Button, ou se chama button.
DEFINITION = re.compile(r"^[ \t]*(?:inline |static |\[\[nodiscard\]\] )*(?:void|bool|float|sui::Box|Box|SU::Rect)\s+"
                        r"(?:\w+::)*(\w*[bB]utton)\s*\([^;{]*\)\s*(?:const\s*)?\{", re.M)
# Nao calculam a posicao de um botao comum.
OTHER = {"onButton", "mouseButton", "onMouseButton", "handleButton", "drawCanvasButton"}


def find(text):
    return sorted(n for n in DEFINITION.findall(text) if n not in OTHER)


def scan():
    out = {}
    for p in sorted((ROOT / "apps/editor").glob("*.[ch]pp")):
        if p.name.startswith("selftest"):
            continue
        if names := find(p.read_text(encoding="utf-8", errors="replace")):
            out[p.name] = names
    return out


def grown(now, base):
    return [f"{f}: {len(n)} (permitido {len(base.get(f, []))}): {', '.join(n)}" for f, n in now.items() if len(n) > len(base.get(f, []))]


def main():
    now = scan()
    total = sum(map(len, now.values()))
    base = json.loads(BASE.read_text(encoding="utf-8")) if BASE.exists() else None
    if "--accept" in sys.argv:
        if base is not None and grown(now, base):
            print("recusado: a linha de base so pode diminuir")
            return 1
        BASE.write_text(json.dumps(now, indent=1, ensure_ascii=False) + "\n", encoding="utf-8", newline="\n")
        print(f"linha de base: {total} funcoes em {len(now)} arquivos")
        return 0
    if base is None:
        print("sem linha de base: rode com --accept")
        return 1
    worse = grown(now, base)
    for line in worse:
        print("PIOROU: " + line)
    print(f"botoes proprios: {total} em {len(now)} arquivos (base {sum(map(len, base.values()))}) | pioras: {len(worse)}")
    return 1 if worse else 0


if __name__ == "__main__":
    sys.exit(main())
