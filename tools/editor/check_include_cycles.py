#!/usr/bin/env python3
"""Reprova se houver ciclo de includes em apps/editor (plano 14, lote E1; lei 15).

Um ciclo obriga todo .cpp novo a arrastar o editor inteiro. Include dentro de #if tambem conta.
Uso: python3 tools/editor/check_include_cycles.py [pasta]   (sai com 1 se houver ciclo)
"""
import pathlib, re, sys

EDITOR = pathlib.Path(__file__).resolve().parents[2] / "apps/editor"
INCLUDE = re.compile(r'^[ \t]*#[ \t]*include[ \t]*"([^"]+)"', re.M)


def graph(root):
    files = {f.resolve() for f in root.rglob("*") if f.suffix in (".hpp", ".cpp", ".h")}
    out = {}
    for f in files:
        names = INCLUDE.findall(f.read_text(encoding="utf-8", errors="replace"))
        # como o compilador: primeiro a pasta de quem inclui, depois apps/editor
        hits = (next((c for c in ((f.parent / n).resolve(), (root / n).resolve()) if c in files), None) for n in names)
        out[f] = [h for h in hits if h]
    return out


def cycles(g):
    """Componentes fortemente conexos com ciclo (Tarjan)."""
    index, low, stack, found = {}, {}, [], []

    def visit(v):
        index[v] = low[v] = len(index)
        stack.append(v)
        for w in g[v]:
            if w not in index:
                visit(w)
                low[v] = min(low[v], low[w])
            elif w in stack:
                low[v] = min(low[v], index[w])
        if low[v] == index[v]:
            comp = stack[stack.index(v):]
            del stack[stack.index(v):]
            if len(comp) > 1 or v in g[v]:
                found.append(comp)

    for v in sorted(g):
        if v not in index:
            visit(v)
    return found


def main():
    root = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else EDITOR).resolve()
    g = graph(root)
    bad = cycles(g)
    for comp in bad:
        print("CICLO:", ", ".join(sorted(f.relative_to(root).as_posix() for f in comp)))
        for f in sorted(comp):
            for h in g[f]:
                if h in comp:
                    print(f"  {f.relative_to(root).as_posix()} -> {h.relative_to(root).as_posix()}")
    print(f"{len(g)} arquivos, {len(bad)} ciclos de include")
    return 1 if bad or not g else 0


if __name__ == "__main__":
    sys.exit(main())
