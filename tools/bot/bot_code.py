#!/usr/bin/env python3
"""Modulo V2 de codigo do mge_bot: symbols, pch-audit e diff-check (stdlib puro)."""

from __future__ import annotations

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
from pathlib import Path
import re
import subprocess
import sys

from bot_files import CPP_EXTS, HDR_EXTS, code_roots, debt, iter_files, type_pattern, untracked

ROOT = Path(__file__).resolve().parents[2]
INC_RE = re.compile(r'^\s*#include\s+"([^"]+)"', re.M)


def _extract_type_members(lines: list[str], start: int) -> list[str]:
    members: list[str] = []
    depth, started = 0, False
    is_class = lines[start].lstrip().startswith("class ")
    access = "private" if is_class else "public"
    for i in range(start, len(lines)):
        line = lines[i]
        stripped = line.split("//", 1)[0].strip()
        if stripped in ("public:", "private:", "protected:"):
            access = stripped[:-1]
            continue
        depth += line.count("{") - line.count("}")
        if line.count("{") > 0:
            started = True
        if started and depth <= 0 and i > start:
            break
        if access == "public" and depth == 1 and stripped and not stripped.startswith("{"):
            if stripped.endswith(";") or "(" in stripped:
                members.append(f"L{i + 1}: {stripped}")
    return members


def _find_type(headers: list[Path], name: str) -> dict:
    pat = type_pattern(name)
    for p in headers:
        try:
            lines = p.read_text(encoding="utf-8", errors="replace").splitlines()
        except OSError:
            continue
        for idx, line in enumerate(lines):
            if pat.match(line):
                return {"type": name, "file": p.relative_to(ROOT).as_posix(), "line": idx + 1, "members": _extract_type_members(lines, idx)}
    return {"type": name, "file": None, "line": 0, "members": []}


def cmd_symbols(args: argparse.Namespace) -> int:
    headers = iter_files(code_roots("engine", "apps"), HDR_EXTS)
    results = [_find_type(headers, t) for t in args.types]
    if args.json:
        print(json.dumps(results, ensure_ascii=False, indent=2))
    else:
        for r in results:
            if not r["file"]:
                print(f"[MISSING] {r['type']}")
                continue
            print(f"=== {r['type']} ({r['file']}:{r['line']}) ===")
            for m in r["members"][:45]:
                print(f"  {m}")
            if len(r["members"]) > 45:
                print(f"  ... +{len(r['members']) - 45} ocultos (use: api {r['type']} <membro>, ou --json)")
    return 0 if all(r["file"] for r in results) else 1


def _has_transitive_include(base_dir: Path, hdr: str, target: str, seen: set[str]) -> bool:
    if hdr in seen:
        return False
    seen.add(hdr)
    if Path(hdr).name == Path(target).name or hdr == target:
        return True
    p = base_dir / hdr
    if not p.exists():
        return False
    txt = p.read_text(encoding="utf-8", errors="replace")
    return any(_has_transitive_include(base_dir, h, target, seen) for h in INC_RE.findall(txt))


def _audit_test_links(cmake_txt: str, expected_lib: str, base_dir: Path, header: str) -> list[str]:
    """Teste que inclui o header mas nao liga a biblioteca dele."""
    warnings: list[str] = []
    exes = re.findall(r"add_executable\(([^\s\)]+)\s+([^)]*)\)", cmake_txt)
    for exe, srcs in exes:
        tests = [base_dir / s for s in srcs.split() if s.startswith("tests/") and (base_dir / s).is_file()]
        if not any(_has_transitive_include(t.parent, h, header, set()) or _has_transitive_include(base_dir, h, header, set())
                   for t in tests for h in INC_RE.findall(t.read_text(encoding="utf-8", errors="replace"))):
            continue
        m = re.search(rf"target_link_libraries\({re.escape(exe)}\s+([^)]+)\)", cmake_txt)
        libs = m.group(1) if m else ""
        if expected_lib not in libs and "tool_editor_engine" not in libs and "SpriteUi::" not in libs:
            warnings.append(f"{exe}: sem link explicito esperado ({libs.strip()})")
    return warnings


def cmd_pch_audit(args: argparse.Namespace) -> int:
    cmake = (ROOT / args.cmake_path).resolve()
    if not cmake.exists():
        print(f"Erro: nao encontrado {args.cmake_path}", file=sys.stderr)
        return 1
    txt = cmake.read_text(encoding="utf-8", errors="replace")
    base_dir = cmake.parent
    cpps = sorted(set(re.findall(r"\b([A-Za-z0-9_./-]+\.cpp)\b", txt)))
    missing: list[str] = []
    for rel in cpps:
        if rel.startswith("tests/") or rel.startswith("tools/"):
            continue
        p = base_dir / rel
        if not p.exists():
            continue
        incs = INC_RE.findall(p.read_text(encoding="utf-8", errors="replace"))
        if not any(_has_transitive_include(base_dir, h, args.header, set()) for h in incs):
            missing.append(rel)
    test_warns = _audit_test_links(txt, args.lib, base_dir, args.header)
    if args.json:
        print(json.dumps({"cmake": args.cmake_path, "header": args.header, "missing_transitive": missing, "test_warnings": test_warns}, ensure_ascii=False, indent=2))
    else:
        print(f"=== PCH AUDIT ({args.cmake_path} -> {args.header}) ===")
        print(f"CPPs sem include transitivo ({len(missing)}): {', '.join(missing) if missing else 'nenhum'}")
        for w in test_warns:
            print(f"  [TEST LINK] {w}")
    return 0


def _changed_files(base: str) -> list[str]:
    p = subprocess.run(["git", "diff", "--name-only", base], cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace")
    files = [line.strip() for line in p.stdout.splitlines() if line.strip()]
    files += untracked()
    return sorted(set(files))


def _run_py(cmd: list[str]) -> dict:
    proc = subprocess.run([sys.executable] + cmd, cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace")
    return {"cmd": " ".join(cmd), "ok": proc.returncode == 0, "out": (proc.stdout + proc.stderr).strip()}


def cmd_diff_check(args: argparse.Namespace) -> int:
    changed = _changed_files(args.base)
    cpp_changed = [f for f in changed if Path(f).suffix in CPP_EXTS and (ROOT / f).exists()]
    tasks = [
        ["tools/leis/check_laws.py"],
        ["tools/tests/check_engine_invariants.py"],
        ["tools/editor/check_include_cycles.py"],
    ]
    with ThreadPoolExecutor(max_workers=4) as pool:
        results = list(pool.map(_run_py, tasks))
    worse, old = debt([ROOT / f for f in cpp_changed])
    results.append({"cmd": "leis 34 e 35 nos arquivos mudados", "ok": not worse, "out": "; ".join(worse) or f"0 pioras; {len(old)} funcoes longas antigas"})
    over_1200 = [f for f in cpp_changed if (ROOT / f).read_text(encoding="utf-8", errors="replace").count("\n") > 1200]
    ok = all(r["ok"] for r in results) and not over_1200
    if args.json:
        print(json.dumps({"ok": ok, "changed": changed, "over_1200": over_1200, "checks": results}, ensure_ascii=False, indent=2))
    else:
        print(f"=== DIFF CHECK (base={args.base}, arquivos={len(changed)}) ===")
        for r in results:
            print(f"[{'OK' if r['ok'] else 'FAIL'}] {r['cmd']}: {r['out'].splitlines()[0] if r['out'] else ''}")
        if over_1200:
            print(f"[LEI 13] Arquivos > 1200L tocados: {', '.join(over_1200)}")
    return 0 if ok else 1


def register(sub: argparse._SubParsersAction) -> None:
    p1 = sub.add_parser("symbols", help="Extrai campos e metodos publicos de tipos C++")
    p1.add_argument("types", nargs="+", help="Nomes de structs/classes")
    p1.add_argument("--json", action="store_true")
    p1.set_defaults(func=cmd_symbols)

    p2 = sub.add_parser("pch-audit", help="Audita includes transitivos e links de teste em CMakeLists.txt")
    p2.add_argument("cmake_path", help="Caminho relativo ao repo para CMakeLists.txt")
    p2.add_argument("header", help="Nome do header (ex: editor_state.hpp)")
    p2.add_argument("--lib", default="tool_editor_state", help="Biblioteca esperada nos testes")
    p2.add_argument("--json", action="store_true")
    p2.set_defaults(func=cmd_pch_audit)

    p3 = sub.add_parser("diff-check", help="Roda leis, invariantes, ciclos e function_lines no diff")
    p3.add_argument("--base", default="HEAD", help="Referencia base do git diff")
    p3.add_argument("--json", action="store_true")
    p3.set_defaults(func=cmd_diff_check)
