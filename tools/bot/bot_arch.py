#!/usr/bin/env python3
"""Modulo Architech do mge_bot: deps, corda e hotspots (stdlib puro)."""

from __future__ import annotations

import argparse
from collections import defaultdict, deque
import json
from pathlib import Path
import re

from bot_files import CPP_EXTS, HDR_EXTS, code_roots, functions, is_test, iter_files as _iter_cpp, lawandorder as lo

ROOT = Path(__file__).resolve().parents[2]
INC_RE = re.compile(r'^\s*#\s*include\s*[<"]([^>"]+)[>"]', re.MULTILINE)


def _build_include_graph() -> tuple[dict[str, list[str]], dict[str, list[str]]]:
    files = _iter_cpp(code_roots("engine", "apps", "tests"), CPP_EXTS)
    by_name: dict[str, list[str]] = defaultdict(list)
    by_rel: dict[str, str] = {}
    for p in files:
        rel = p.relative_to(ROOT).as_posix()
        by_rel[rel] = rel
        by_name[p.name].append(rel)
    fwd: dict[str, list[str]] = defaultdict(list)
    rev: dict[str, list[str]] = defaultdict(list)
    for p in files:
        src = p.relative_to(ROOT).as_posix()
        txt = p.read_text(encoding="utf-8", errors="replace")
        for inc in INC_RE.findall(txt):
            tgt = None
            cand = (p.parent / inc).resolve()
            if cand.is_relative_to(ROOT) and cand.relative_to(ROOT).as_posix() in by_rel:
                tgt = cand.relative_to(ROOT).as_posix()
            elif inc in by_rel:
                tgt = inc
            else:
                hits = [r for r in by_name.get(Path(inc).name, []) if r.endswith("/" + inc)]
                if hits:
                    tgt = hits[0]
            if tgt and tgt not in fwd[src]:
                fwd[src].append(tgt)
                rev[tgt].append(src)
    return fwd, rev


def _bfs(adj: dict[str, list[str]], start: str, max_depth: int) -> list[tuple[str, str, int]]:
    edges: list[tuple[str, str, int]] = []
    seen = {start}
    q: deque[tuple[str, int]] = deque([(start, 0)])
    while q:
        u, d = q.popleft()
        if d >= max_depth:
            continue
        for v in adj.get(u, []):
            edges.append((u, v, d + 1))
            if v not in seen:
                seen.add(v)
                q.append((v, d + 1))
    return edges


def cmd_deps(args: argparse.Namespace) -> int:
    fwd, rev = _build_include_graph()
    tgt = args.target.replace("\\", "/")
    matches = [k for k in set(fwd) | set(rev) if k == tgt or k.endswith("/" + tgt) or Path(k).name == tgt]
    if not matches:
        print(f"Alvo '{args.target}' nao encontrado no grafo de includes.")
        return 1
    root = sorted(matches, key=len)[0]
    f_edges = _bfs(fwd, root, 4)
    r_edges = _bfs(rev, root, 4)
    violations = [(u, v) for u, v, _ in f_edges if u.startswith("engine/") and v.startswith("apps/editor/")]
    if args.mermaid:
        print("flowchart LR")
        for u, v, _ in f_edges[:40]:
            print(f'  "{Path(u).name}" --> "{Path(v).name}"')
        return 0
    print(f"DEPS {root} | fan-out={len(fwd.get(root, []))} | fan-in={len(rev.get(root, []))} | blast-radius={len({v for _, v, _ in r_edges})}")
    if args.layers:
        for layer in ("apps/", "engine/", "third_party/", "tests/"):
            cnt = len({v for _, v, _ in r_edges if v.startswith(layer)})
            print(f"  camada {layer}: {cnt} dependente(s)")
    for u, v, d in f_edges[:25]:
        print(f"  {'  ' * (d - 1)}-> {v}")
    if violations:
        print(f"VIOLACOES DE FRONTEIRA ({len(violations)}):")
        for u, v in violations:
            print(f"  ! {u} -> {v}")
        return 1
    return 0


def _calls(files: list[tuple[str, str]], cache: dict, sym: str) -> list[tuple[str, int, str, int]]:
    """(funcao que chama, linha, arquivo, tamanho dela). Pula declaracao, definicao e comentario."""
    pat = re.compile(rf"\b{re.escape(sym)}\s*\(")
    out: list[tuple[str, int, str, int]] = []
    for rel, txt in files:
        if sym not in txt:
            continue
        if rel not in cache:
            cache[rel] = functions(txt)
        clean, fns = cache[rel]
        done: set[int] = set()
        for i, ln in enumerate(clean, 1):
            if not pat.search(ln):
                continue
            fn = next((f for f in fns if f[1] <= i <= f[2]), None)
            head = fn and fn[0].split("::")[-1] == sym and "{" not in "".join(clean[fn[1] - 1:i - 1])
            if fn and not head and fn[1] not in done:
                done.add(fn[1])
                out.append((fn[0], i, rel, fn[2] - fn[1] + 1))
    return out


def cmd_corda(args: argparse.Namespace) -> int:
    files = [(p.relative_to(ROOT).as_posix(), p.read_text(encoding="utf-8", errors="replace"))
             for p in _iter_cpp(code_roots("engine", "apps"), CPP_EXTS)]
    cache: dict = {}
    nodes: list[tuple[str, str, int, str, int]] = []
    start = args.symbol.split("::")[-1]
    q: deque[tuple[str, int]] = deque([(start, 0)])
    visited = {start}
    while q and len(nodes) < 200:
        sym, d = q.popleft()
        if d >= args.depth:
            continue
        for caller, ln, rel, size in _calls(files, cache, sym):
            nodes.append((caller, sym, ln, rel, size))
            short = caller.split("::")[-1]
            if short not in visited and (args.tests or not is_test(rel)):   # quem chama um teste nao interessa
                visited.add(short)
                q.append((short, d + 1))
    if args.mermaid:
        print("sequenceDiagram")
        for caller, sym, ln, rel, _ in nodes[:25]:
            print(f"  {caller}->>{sym}: {Path(rel).name}:{ln}")
        return 0
    tests = [] if args.tests else [n for n in nodes if is_test(n[3])]
    nodes = [n for n in nodes if n not in tests]
    print(f"CORDA '{args.symbol}' ({len(nodes)} elos" + ("; busca parou no limite" if q and len(nodes) >= 200 else "") + "):")
    for caller, sym, ln, rel, size in nodes[:60]:
        print(f"  {caller} -> {sym} ({rel}:{ln})" + (f" [Lei34:{size}L]" if size > lo.MAX_FN else ""))
    if len(nodes) > 60:
        print(f"  ... +{len(nodes) - 60} elos ocultos (diminua --depth)")
    if tests:
        names = sorted({Path(n[3]).name for n in tests})
        print(f"  testes: {len(tests)} chamadas em {len(names)} arquivos ({', '.join(names[:6])}" + (", ..." if len(names) > 6 else "") + "); use --tests")
    return 0


def cmd_hotspots(args: argparse.Namespace) -> int:
    files = _iter_cpp(code_roots("engine", "apps", "tests"), CPP_EXTS)
    big_files: list[dict] = []
    for p in files:
        n = p.read_text(encoding="utf-8", errors="replace").count("\n")
        if n > 1000:
            big_files.append({"lines": n, "file": p.relative_to(ROOT).as_posix()})
    big_files.sort(key=lambda x: -x["lines"])
    long_fns = [{"lines": n, "file": rel, "line": line, "func": key.split("::", 1)[1]}
                for rel, key, line, n, _ in lo.measure(ROOT)[1] if n > lo.MAX_FN and not lo.is_test(rel)]
    long_fns.sort(key=lambda x: -x["lines"])
    orphan_hdrs: list[str] = []
    if args.dup_check:
        _, rev = _build_include_graph()
        hdrs = _iter_cpp([ROOT / "engine", ROOT / "third_party" / "SpriteUi" / "include"], HDR_EXTS)
        for h in hdrs:
            rel = h.relative_to(ROOT).as_posix()
            users = [u for u in rev.get(rel, []) if not lo.is_test(u)]
            if not users:
                orphan_hdrs.append(rel)
    if args.json:
        print(json.dumps({"files_gt_1000": big_files, "funcs_gt_80": long_fns[:20], "orphan_headers": orphan_hdrs[:30]}, indent=2))
        return 0
    print(f"=== HOTSPOTS: Arquivos >1000L ({len(big_files)}) ===")
    for item in big_files[:15]:
        print(f"  {item['lines']:5d}L  {item['file']}")
    print(f"\n=== Top Funcoes >80L ({len(long_fns)}) ===")
    for f in long_fns[:15]:
        print(f"  {f['lines']:4d}L  {f['file']}:{f['line']} {f['func']}")
    if args.dup_check:
        print(f"\n=== Headers que so teste inclui, ou ninguem ({len(orphan_hdrs)}) ===")
        for h in orphan_hdrs[:20]:
            print(f"  {h}")
    return 0


def register(sub: argparse._SubParsersAction) -> None:
    p_deps = sub.add_parser("deps", help="Grafo de #include, fan-in/out e fronteiras")
    p_deps.add_argument("target")
    p_deps.add_argument("--mermaid", action="store_true")
    p_deps.add_argument("--layers", action="store_true")
    p_deps.set_defaults(func=cmd_deps)

    p_corda = sub.add_parser("corda", help="Cadeia de chamadas/referencias com alerta Lei 34")
    p_corda.add_argument("symbol")
    p_corda.add_argument("--depth", type=int, default=3)
    p_corda.add_argument("--mermaid", action="store_true")
    p_corda.add_argument("--tests", action="store_true", help="Lista tambem as chamadas feitas por testes")
    p_corda.set_defaults(func=cmd_corda)

    p_hot = sub.add_parser("hotspots", help="Radar de divida estrutural (Lei 13/34)")
    p_hot.add_argument("--dup-check", action="store_true")
    p_hot.add_argument("--json", action="store_true")
    p_hot.set_defaults(func=cmd_hotspots)
