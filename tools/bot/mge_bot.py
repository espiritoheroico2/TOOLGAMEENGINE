#!/usr/bin/env python3
"""Bot interno da ToolEngine: scan, api, precheck e context (stdlib puro)."""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import re
import subprocess
import sys

BOT_DIR = str(Path(__file__).resolve().parent)
if BOT_DIR not in sys.path:
    sys.path.insert(0, BOT_DIR)

import bot_arch
import bot_audit
import bot_code
import bot_lab
import bot_read
from bot_files import CPP_EXTS, HDR_EXTS, code_roots, debt, functions, is_test, iter_files, type_pattern
import bot_ui
import bot_web

ROOT = Path(__file__).resolve().parents[2]


def run_tool(cmd: list[str]) -> dict:
    proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace")
    txt = (proc.stdout + proc.stderr).strip()
    return {"cmd": " ".join(cmd[1:]), "ok": proc.returncode == 0, "output": txt}


def top_largest_files(limit: int = 10) -> list[dict]:
    files = iter_files([ROOT / "engine", ROOT / "apps", ROOT / "tests"], CPP_EXTS)
    counts: list[tuple[int, str]] = []
    for p in files:
        try:
            lines = p.read_text(encoding="utf-8", errors="replace").count("\n")
            counts.append((lines, p.relative_to(ROOT).as_posix()))
        except OSError:
            continue
    counts.sort(reverse=True)
    return [{"lines": n, "file": f} for n, f in counts[:limit]]


def cmd_scan(as_json: bool) -> int:
    cmds = [
        [sys.executable, "tools/leis/check_laws.py"],
        [sys.executable, "tools/leis/lawandorder.py", "--check"],
        [sys.executable, "tools/tests/check_engine_invariants.py"],
        [sys.executable, "tools/editor/check_include_cycles.py"],
        [sys.executable, "tools/docs/bugcout.py", "--check"],  # varredura nao grava documento
    ]
    with ThreadPoolExecutor(max_workers=6) as pool:
        futs = [pool.submit(run_tool, c) for c in cmds]
        top_fut = pool.submit(top_largest_files, 10)
        checks = [f.result() for f in futs]
        largest = top_fut.result()
    all_ok = all(c["ok"] for c in checks)
    data = {"ok": all_ok, "checks": checks, "largest_files": largest}
    if as_json:
        print(json.dumps(data, ensure_ascii=False, indent=2))
    else:
        print("=== MGE BOT SCAN ===")
        for c in checks:
            mark = "OK" if c["ok"] else "FAIL"
            print(f"[{mark}] {c['cmd']}: {c['output'].splitlines()[0] if c['output'] else ''}")
        print("\nTop 10 arquivos (Lei 13 <= 1200L):")
        for item in largest:
            flag = " [>1200!]" if item["lines"] > 1200 else ""
            print(f"  {item['lines']:5d}L  {item['file']}{flag}")
    return 0 if all_ok else 1


def extract_brace_block(lines: list[str], start: int, max_lines: int = 120) -> list[str]:
    block: list[str] = []
    depth = 0
    opened = False
    for idx in range(start, min(len(lines), start + max_lines)):
        line = lines[idx]
        block.append(f"{idx + 1}: {line.rstrip()}")
        depth += line.count("{") - line.count("}")
        if "{" in line:
            opened = True
        if opened and depth <= 0:
            break
        if not opened and ";" in line and idx > start:
            break
    return block


def search_header_api(path: Path, sym: str, member: str | None) -> list[str]:
    text = path.read_text(encoding="utf-8", errors="replace")
    if sym not in text:
        return []
    lines = text.splitlines()
    pat = type_pattern(sym)
    rel = path.relative_to(ROOT).as_posix()
    hits: list[str] = []
    for i, line in enumerate(lines):
        if pat.search(line):
            block = extract_brace_block(lines, i, len(lines))
            if member:
                ml = member.lower()
                filtered = [block[0]] + [b for b in block[1:] if ml in b.lower()]
                if len(filtered) > 1:
                    hits.append(f"--- {rel}:{i + 1} ---\n" + "\n".join(filtered))
            else:
                more = [f"... (+{len(block) - 120} linhas; use: api {sym} <membro>)"] if len(block) > 120 else []
                hits.append(f"--- {rel}:{i + 1} ---\n" + "\n".join(block[:120] + more))
    if hits or member:
        return hits
    fn_pat = re.compile(rf"\b{re.escape(sym)}\s*\([^;]*\)\s*(?:const|noexcept|override|\s)*[;{{]")
    for i, line in enumerate(lines):
        if fn_pat.search(line):
            hits.append(f"{rel}:{i + 1}: {line.strip()}")
    return hits


def cmd_api(symbol: str, member: str | None) -> int:
    headers = iter_files(code_roots("engine", "apps"), HDR_EXTS)
    results: list[str] = []
    with ThreadPoolExecutor(max_workers=8) as pool:
        for res in pool.map(lambda p: search_header_api(p, symbol, member), headers):
            results.extend(res)
    if not results:
        print(f"Nenhum simbolo '{symbol}'" + (f" (membro '{member}')" if member else "") + " encontrado.")
        return 1
    for r in results[:10]:
        print(r)
    if len(results) > 10:
        print(f"... (+{len(results) - 10} ocorrencias)")
    return 0


def collect_include_dirs() -> list[Path]:
    dirs = [ROOT, ROOT / "apps" / "editor", ROOT / "tests"]
    for base in (ROOT / "engine", ROOT / "third_party"):
        if base.exists():
            for inc in base.rglob("include"):
                if inc.is_dir():
                    dirs.append(inc)
    return dirs


def check_cpp_file(path: Path, inc_dirs: list[Path]) -> list[str]:
    errs: list[str] = []
    rel = path.relative_to(ROOT).as_posix() if path.is_relative_to(ROOT) else str(path)
    txt = path.read_text(encoding="utf-8", errors="replace")
    lines = txt.splitlines()
    if len(lines) > 1200:
        errs.append(f"{rel}: Lei 13 violada ({len(lines)}L > 1200L)")
    if path.suffix in HDR_EXTS and "#pragma once" not in txt and not re.search(r"#ifndef\s+\w+", txt):
        errs.append(f"{rel}: header sem #pragma once")
    if "std::getenv" in txt and "<cstdlib>" not in txt and "<stdlib.h>" not in txt:
        errs.append(f"{rel}: usa std::getenv sem #include <cstdlib>")
    sv_vars = set(re.findall(r"\b(?:std::)?string_view\s+(\w+)\b", txt))
    for i, line in enumerate(lines, 1):
        m_pb = re.search(r"\.push_back\(\s*(\w+)\s*\)", line)
        if m_pb and m_pb.group(1) in sv_vars:
            errs.append(f"{rel}:{i}: push_back de string_view '{m_pb.group(1)}' (conversao explicita pode ser necessaria)")
        m_inc = re.match(r'^\s*#\s*include\s+"([^"]+)"', line)
        if m_inc:
            inc_name = m_inc.group(1)
            candidates = [path.parent / inc_name] + [d / inc_name for d in inc_dirs]
            if not any(c.exists() for c in candidates):
                errs.append(f"{rel}:{i}: include relativo inexistente \"{inc_name}\"")
    return errs


def cmd_precheck(files: list[str]) -> int:
    paths = [(ROOT / f).resolve() if not Path(f).is_absolute() else Path(f) for f in files]
    missing = [str(p) for p in paths if not p.exists()]
    if missing:
        for m in missing:
            print(f"ERRO: arquivo nao encontrado: {m}")
        return 1
    inc_dirs = collect_include_dirs()
    errors: list[str] = []
    for p in paths:
        errors.extend(check_cpp_file(p, inc_dirs))
    worse, old = debt(paths)
    errors.extend(worse)
    if old:
        print(f"Aviso, divida antiga da Lei 34 ({len(old)}): " + "; ".join(old))
    if errors:
        print("PRECHECK FALHOU:")
        for e in errors:
            print(f"  - {e}")
        return 1
    print(f"PRECHECK OK ({len(paths)} arquivo(s), Lei 13/34/35/includes/cstdlib/pragma OK)")
    return 0


def search_context_file(path: Path, tokens: list[str]) -> list[tuple[str, str]]:
    rel = path.relative_to(ROOT).as_posix()
    txt = path.read_text(encoding="utf-8", errors="replace")
    low_txt = txt.lower()
    if not all(tok in low_txt for tok in tokens):
        return []
    bucket = "docs" if path.suffix == ".md" else ("tests" if is_test(rel) else "callers")
    def_lines: set[int] = set()
    type_pat = None
    if bucket == "callers" and len(tokens) == 1:
        type_pat = re.compile(type_pattern(tokens[0]).pattern, re.I)
        def_lines = {line for name, line, _ in functions(txt)[1] if name.lower().split("::")[-1] == tokens[0]}
    hits: list[tuple[str, str]] = []
    for i, line in enumerate(txt.splitlines(), 1):
        low = line.lower()
        if all(tok in low for tok in tokens):
            is_def = i in def_lines or (type_pat and type_pat.search(line))
            hits.append(("defs" if is_def else bucket, f"{rel}:{i}: {line.strip()[:120]}"))
    return hits


def cmd_context(term: str, limit: int) -> int:
    code_files = iter_files(code_roots("engine", "apps", "tests"), CPP_EXTS)
    doc_files = iter_files([ROOT / "docs"], {".md"})
    tokens = [t for t in term.lower().split() if t]
    grouped: dict[str, list[str]] = {"defs": [], "callers": [], "tests": [], "docs": []}
    with ThreadPoolExecutor(max_workers=8) as pool:
        for hits in pool.map(lambda p: search_context_file(p, tokens), code_files + doc_files):
            for cat, rest in hits:
                grouped[cat].append(rest)
    for label, key in [("Definicoes", "defs"), ("Chamadores", "callers"), ("Testes", "tests"), ("Documentos", "docs")]:
        items = grouped[key]
        print(f"=== {label} ({len(items)}" + (f", mostrando {limit}; use --limit" if len(items) > limit else "") + ") ===")
        for item in items[:limit]:
            print(f"  {item}")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="mge_bot", description="Bot de varredura e pre-check da ToolEngine")
    sub = parser.add_subparsers(dest="cmd", required=True)
    p_scan = sub.add_parser("scan", help="Painel de saude da engine")
    p_scan.add_argument("--json", action="store_true", help="Saida em JSON")
    p_api = sub.add_parser("api", help="Busca definicao e assinaturas em headers")
    p_api.add_argument("symbol")
    p_api.add_argument("member", nargs="?")
    p_pre = sub.add_parser("precheck", help="Verificador pre-build para arquivos C++")
    p_pre.add_argument("files", nargs="+")
    p_ctx = sub.add_parser("context", help="Mapa cirurgico de definicoes, chamadores, testes e docs")
    p_ctx.add_argument("term")
    p_ctx.add_argument("--limit", type=int, default=20)
    for mod in (bot_code, bot_audit, bot_ui, bot_arch, bot_web, bot_read, bot_lab):
        mod.register(sub)
    args = parser.parse_args(argv)
    if hasattr(args, "func"):
        return args.func(args)
    if args.cmd == "scan":
        return cmd_scan(args.json)
    if args.cmd == "api":
        return cmd_api(args.symbol, args.member)
    if args.cmd == "precheck":
        return cmd_precheck(args.files)
    return cmd_context(args.term, args.limit)


if __name__ == "__main__":
    raise SystemExit(main())
