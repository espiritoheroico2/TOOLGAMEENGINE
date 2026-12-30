#!/usr/bin/env python3
"""Modulo Architech do mge_bot: deps, corda e hotspots (stdlib puro)."""

from __future__ import annotations

import argparse
from collections import defaultdict, deque
import json
from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
CPP_EXTS = {".hpp", ".h", ".cpp", ".cc", ".cxx"}
HDR_EXTS = {".hpp", ".h"}
SKIP_DIRS = {"build", "out", ".git", ".vs", ".vscode", "__pycache__"}
INC_RE = re.compile(r'^\s*#\s*include\s+"([^"]+)"', re.MULTILINE)


def _iter_cpp(roots: list[Path], exts: set[str] = CPP_EXTS) -> list[Path]:
    out: list[Path] = []
    for base in roots:
        if not base.exists():
            continue
        for p in base.rglob("*"):
            if p.is_file() and p.suffix in exts and not any(part in SKIP_DIRS for part in p.relative_to(ROOT).parts):
                out.append(p)
    return out


def _build_include_graph() -> tuple[dict[str, list[str]], dict[str, list[str]]]:
    roots = [ROOT / "engine", ROOT / "apps", ROOT / "tests", ROOT / "third_party" / "SpriteUi"]
    files = _iter_cpp(roots)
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
                hits = [r for r in by_name.get(Path(inc).name, []) if r.endswith(inc)]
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
            cnt = sum(1 for _, v, _ in r_edges if v.startswith(layer))
            print(f"  camada {layer}: {cnt} dependente(s)")
    for u, v, d in f_edges[:25]:
        print(f"  {'  ' * (d - 1)}-> {v}")
    if violations:
        print(f"VIOLACOES DE FRONTEIRA ({len(violations)}):")
        for u, v in violations:
            print(f"  ! {u} -> {v}")
        return 1
    return 0


def _fn_lengths(paths: list[Path]) -> dict[str, int]:
    rels = [p.relative_to(ROOT).as_posix() for p in paths]
    proc = subprocess.run([sys.executable, "tools/leis/function_lines.py", *rels],
                          cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace")
    out: dict[str, int] = {}
    for ln in (proc.stdout + proc.stderr).splitlines():
        m = re.match(r"^(.+?):(\d+):\s+(\S+)\s+tem\s+(\d+)\s+linhas", ln)
        if m:
            out[f"{m.group(1)}:{m.group(3)}"] = int(m.group(4))
    return out


def _enclosing_func(lines: list[str], idx: int) -> str:
    for j in range(idx, max(-1, idx - 60), -1):
        m = re.match(r"^\s*(?:[\w:~<>]+\s+)+([\w~]+)\s*\([^;]*\)\s*(?:const|noexcept|override|\s)*\{", lines[j])
        if m and m.group(1) not in {"if", "for", "while", "switch", "catch"}:
            return m.group(1)
    return "<global>"


def cmd_corda(args: argparse.Namespace) -> int:
    files = _iter_cpp([ROOT / "engine", ROOT / "apps"])
    pat = re.compile(rf"\b{re.escape(args.symbol)}\s*\(")
    nodes: list[tuple[str, str, int, str]] = []
    seen_files: set[Path] = set()
    q: deque[tuple[str, int]] = deque([(args.symbol, 0)])
    visited = {args.symbol}
    while q and len(nodes) < 40:
        sym, d = q.popleft()
        if d >= args.depth:
            continue
        p_sym = pat if sym == args.symbol else re.compile(rf"\b{re.escape(sym)}\s*\(")
        for p in files:
            txt = p.read_text(encoding="utf-8", errors="replace")
            if sym not in txt:
                continue
            lines = txt.splitlines()
            for i, ln in enumerate(lines):
                if p_sym.search(ln):
                    caller = _enclosing_func(lines, i)
                    rel = p.relative_to(ROOT).as_posix()
                    nodes.append((caller, sym, i + 1, rel))
                    seen_files.add(p)
                    if caller not in {"<global>", sym} and caller not in visited:
                        visited.add(caller)
                        q.append((caller, d + 1))
                    break
    long_fns = _fn_lengths(list(seen_files)[:25]) if seen_files else {}
    if args.mermaid:
        print("sequenceDiagram")
        for caller, sym, ln, rel in nodes[:25]:
            print(f"  {caller}->>{sym}: {Path(rel).name}:{ln}")
        return 0
    print(f"CORDA '{args.symbol}' ({len(nodes)} elos):")
    for caller, sym, ln, rel in nodes:
        tag = f" [Lei34:{long_fns[f'{rel}:{caller}']}L]" if f"{rel}:{caller}" in long_fns else ""
        print(f"  {caller} -> {sym} ({rel}:{ln}){tag}")
    return 0


def cmd_hotspots(args: argparse.Namespace) -> int:
    files = _iter_cpp([ROOT / "engine", ROOT / "apps", ROOT / "tests"])
    big_files: list[dict] = []
    for p in files:
        n = p.read_text(encoding="utf-8", errors="replace").count("\n") + 1
        if n > 1000:
            big_files.append({"lines": n, "file": p.relative_to(ROOT).as_posix()})
    big_files.sort(key=lambda x: -x["lines"])
    proc = subprocess.run([sys.executable, "tools/leis/function_lines.py"],
                          cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace")
    long_fns: list[dict] = []
    for ln in (proc.stdout + proc.stderr).splitlines():
        m = re.match(r"^(.+?):(\d+):\s+(\S+)\s+tem\s+(\d+)\s+linhas", ln)
        if m:
            long_fns.append({"lines": int(m.group(4)), "file": m.group(1), "line": int(m.group(2)), "func": m.group(3)})
    long_fns.sort(key=lambda x: -x["lines"])
    orphan_hdrs: list[str] = []
    if args.dup_check:
        _, rev = _build_include_graph()
        hdrs = _iter_cpp([ROOT / "engine", ROOT / "third_party" / "SpriteUi" / "include"], HDR_EXTS)
        for h in hdrs:
            rel = h.relative_to(ROOT).as_posix()
            users = [u for u in rev.get(rel, []) if u.startswith("apps/editor/") or u.startswith("engine/")]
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
        print(f"\n=== Headers sem #include em engine/ ou apps/editor/ ({len(orphan_hdrs)}) ===")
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
    p_corda.set_defaults(func=cmd_corda)

    p_hot = sub.add_parser("hotspots", help="Radar de divida estrutural (Lei 13/34)")
    p_hot.add_argument("--dup-check", action="store_true")
    p_hot.add_argument("--json", action="store_true")
    p_hot.set_defaults(func=cmd_hotspots)
