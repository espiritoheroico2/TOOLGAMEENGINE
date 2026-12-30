"""Arquivos e funcoes que o mge_bot varre: uma lista so de pastas para todos os comandos."""
from __future__ import annotations

from pathlib import Path
import re
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools" / "leis"))
import check_laws  # noqa: E402
import function_lines  # noqa: E402
import lawandorder  # noqa: E402

CPP_EXTS = {".hpp", ".h", ".cpp", ".cc", ".cxx"}
HDR_EXTS = {".hpp", ".h"}
SKIP_DIRS = {".git", ".vs", ".vscode", "node_modules"} | check_laws.FOREIGN   # codigo de terceiros fica fora
OWN_LIBS = ["LightPrism", "Newtoon", "PrincipiaSound", "SpriteUi"]


def code_roots(*first: str) -> list[Path]:
    return [ROOT / d for d in first] + [ROOT / "third_party" / lib for lib in OWN_LIBS]


def iter_files(roots: list[Path], exts: set[str]) -> list[Path]:
    out: list[Path] = []
    for base in roots:
        if base.exists():
            out += [p for p in sorted(base.rglob("*")) if p.suffix in exts and not SKIP_DIRS & set(p.relative_to(base).parts[:-1]) and p.is_file()]
    return out


def is_test(rel: str) -> bool:
    return lawandorder.is_test(rel)


def functions(text: str) -> tuple[list[str], list[tuple[str, int, int]]]:
    """(linhas sem comentario nem texto, [(nome, primeira linha, ultima linha)])."""
    clean = function_lines.NOISE.sub(function_lines.blank, text.replace("\r\n", "\n")).split("\n")
    return clean, [(name, line, line + size - 1) for name, line, size in function_lines.functions(text)]


def type_pattern(name: str) -> re.Pattern[str]:
    """Definicao (com corpo) de struct, class ou enum; ignora declaracao adiantada e tipo aninhado Fora::Dentro."""
    return re.compile(rf"^\s*(?:template\s*<.*>\s*)?(?:struct|class|enum(?:\s+class)?)\s+(?:alignas\([^)]*\)\s+)?{re.escape(name)}\b(?!\s*::)(?![^{{]*;)")


def untracked() -> list[str]:
    """Arquivos novos que o git diff nao mostra."""
    p = subprocess.run(["git", "ls-files", "--others", "--exclude-standard"], cwd=ROOT, capture_output=True, text=True, encoding="utf-8", errors="replace")
    return [ln for ln in p.stdout.splitlines() if ln]


def debt(paths: list[Path]) -> tuple[list[str], list[str]]:
    """(funcoes que pioraram, divida antiga ja registrada) das leis 34 e 35, pela regua do LAWANDORDER.md."""
    lo = lawandorder
    base = lo.json.loads(lo.BASE.read_text(encoding="utf-8"))["debt"]
    fns = []
    for p in paths:
        if p.suffix in CPP_EXTS and p.is_relative_to(ROOT):
            rel = p.relative_to(ROOT).as_posix()
            fns += [(rel, *x) for x in lo.functions(rel, p.read_text(encoding="utf-8", errors="replace"))]
    now = lo.debt(fns)
    bad = check_laws.worse(now, base)
    old = [f"{key} ({n} linhas)" for key, n in now["34"].items() if n <= base["34"].get(key, 0)]
    return bad, old
