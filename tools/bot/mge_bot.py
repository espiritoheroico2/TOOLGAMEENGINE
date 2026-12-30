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
import bot_ui
import bot_web

ROOT = Path(__file__).resolve().parents[2]
CPP_EXTS = {".hpp", ".h", ".cpp", ".cc", ".cxx"}
HDR_EXTS = {".hpp", ".h"}
SKIP_DIRS = {"build", "out", ".git", ".vs", ".vscode", "node_modules", "__pycache__"}


def iter_files(roots: list[Path], exts: set[str]) -> list[Path]:
    out: list[Path] = []
    for base in roots:
        if not base.exists():
            continue
        for p in base.rglob("*"):
            if p.is_file() and p.suffix in exts and not any(part in SKIP_DIRS for part in p.relative_to(ROOT).parts):
                out.append(p)
    return out


def run_tool(cmd: list[str]) -> dict:
    proc = subprocess.run(cmd, cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace")
    txt = (proc.stdout + proc.stderr).strip()
    return {"cmd": " ".join(cmd[1:]), "ok": proc.returncode == 0, "output": txt}


def top_largest_files(limit: int = 10) -> list[dict]:
    files = iter_files([ROOT / "engine", ROOT / "apps", ROOT / "tests"], CPP_EXTS)
    counts: list[tuple[int, str]] = []
    for p in files:
        try:
            lines = p.read_text(encoding="utf-8", errors="replace").count("\n") + 1
            counts.append((lines, p.relative_to(ROOT).as_posix()))
        except OSError:
            continue
    counts.sort(reverse=True)
    return [{"lines": n, "file": f} for n, f in counts[:limit]]


def cmd_scan(as_json: bool) -> int:
    cmds = [
        [sys.executable, "tools/leis/check_laws.py"],
        [sys.executable, "tools/tests/check_engine_invariants.py"],
        [sys.executable, "tools/editor/check_include_cycles.py"],
        [sys.executable, "tools/docs/bugcout.py"],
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
    pat = re.compile(rf"\b(?:class|struct|enum\s+class|enum)\s+{re.escape(sym)}\b")
    rel = path.relative_to(ROOT).as_posix()
    hits: list[str] = []
    for i, line in enumerate(lines):
        if pat.search(line):
            block = extract_brace_block(lines, i, 1200 if member else 120)
            if member:
                ml = member.lower()
                filtered = [block[0]] + [b for b in block[1:] if ml in b.lower()]
                if len(filtered) > 1:
                    hits.append(f"--- {rel}:{i + 1} ---\n" + "\n".join(filtered))
            else:
                hits.append(f"--- {rel}:{i + 1} ---\n" + "\n".join(block))
    if hits or member:
        return hits
    fn_pat = re.compile(rf"\b{re.escape(sym)}\s*\([^;]*\)\s*(?:const|noexcept|override|\s)*[;{{]")
    for i, line in enumerate(lines):
        if fn_pat.search(line):
            hits.append(f"{rel}:{i + 1}: {line.strip()}")
    return hits


def cmd_api(symbol: str, member: str | None) -> int:
    roots = [ROOT / "engine", ROOT / "apps", ROOT / "third_party" / "SpriteUi" / "include"]
    headers = iter_files(roots, HDR_EXTS)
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
    rel_args = [p.relative_to(ROOT).as_posix() if p.is_relative_to(ROOT) else str(p) for p in paths]
    fl = run_tool([sys.executable, "tools/leis/function_lines.py", *rel_args])
    if not fl["ok"]:
        errors.extend([ln for ln in fl["output"].splitlines() if "tem " in ln and "maximo" in ln])
    if errors:
        print("PRECHECK FALHOU:")
        for e in errors:
            print(f"  - {e}")
        return 1
    print(f"PRECHECK OK ({len(paths)} arquivo(s), Lei 13/34/includes/cstdlib/pragma OK)")
    return 0


def search_context_file(path: Path, term: str, def_pat: re.Pattern[str]) -> tuple[str, list[str]]:
    rel = path.relative_to(ROOT).as_posix()
    txt = path.read_text(encoding="utf-8", errors="replace")
    if term not in txt:
        return ("", [])
    bucket = "docs" if path.suffix == ".md" else ("tests" if "tests/" in rel else "callers")
    hits: list[str] = []
    for i, line in enumerate(txt.splitlines(), 1):
        if term in line:
            tag = "defs" if (bucket == "callers" and def_pat.search(line)) else bucket
            hits.append(f"{tag}|{rel}:{i}: {line.strip()[:120]}")
    return (bucket, hits)


def cmd_context(term: str, limit: int) -> int:
    code_roots = [ROOT / "engine", ROOT / "apps", ROOT / "tests", ROOT / "third_party" / "SpriteUi"]
    code_files = iter_files(code_roots, CPP_EXTS)
    doc_files = iter_files([ROOT / "docs"], {".md"})
    def_pat = re.compile(rf"\b(?:class|struct|enum\s+class|enum)\s+{re.escape(term)}\b")
    grouped: dict[str, list[str]] = {"defs": [], "callers": [], "tests": [], "docs": []}
    with ThreadPoolExecutor(max_workers=8) as pool:
        for _, hits in pool.map(lambda p: search_context_file(p, term, def_pat), code_files + doc_files):
            for h in hits:
                cat, rest = h.split("|", 1)
                if len(grouped[cat]) < limit:
                    grouped[cat].append(rest)
    for label, key in [("Definicoes", "defs"), ("Chamadores", "callers"), ("Testes", "tests"), ("Documentos", "docs")]:
        print(f"=== {label} ({len(grouped[key])}) ===")
        for item in grouped[key]:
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
    for mod in (bot_code, bot_audit, bot_ui, bot_arch, bot_web):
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
