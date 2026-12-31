"""Leitura economica do mge_bot: outline, show, changed e log. Mostra so o que interessa, com teto de linhas."""
from __future__ import annotations

import argparse
from collections import Counter
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
import re
import subprocess

from bot_files import CPP_EXTS, code_roots, functions, is_test, iter_files, type_pattern

ROOT = Path(__file__).resolve().parents[2]
ANY_TYPE = re.compile(r"^\s*(?:template\s*<.*>\s*)?(struct|class|enum(?:\s+class)?)\s+(\w+)(?![^{]*;)[^{;]*\{?")
WIDTH = 200


def _read(path: Path) -> str:
    return path.read_text(encoding="utf-8", errors="replace").replace("\r\n", "\n")


def _resolve(name: str) -> list[Path]:
    """Caminho do repositorio, ou so o nome do arquivo."""
    direct = Path(name) if Path(name).is_absolute() else ROOT / name
    if direct.is_file():
        return [direct]
    return [p for p in iter_files(code_roots("engine", "apps", "tests"), CPP_EXTS) if p.as_posix().endswith("/" + name)]


def _rel(path: Path) -> str:
    return path.relative_to(ROOT).as_posix() if path.is_relative_to(ROOT) else path.as_posix()


def _clip(line: str) -> str:
    return line if len(line) <= WIDTH else line[:WIDTH] + " ...(cortada)"


def _with_comment(lines: list[str], first: int) -> int:
    """Primeira linha contando o comentario colado em cima."""
    while first > 1 and lines[first - 2].lstrip().startswith("//"):
        first -= 1
    return first


def _type_end(clean: list[str], first: int) -> int:
    depth = 0
    for i in range(first - 1, len(clean)):
        depth += clean[i].count("{") - clean[i].count("}")
        if depth <= 0 and ("}" in clean[i] or ";" in clean[i]):
            return i + 1
    return len(clean)


def cmd_outline(args: argparse.Namespace) -> int:
    paths = _resolve(args.file)
    if len(paths) != 1:
        print(f"ERRO: '{args.file}' tem {len(paths)} arquivos" + "".join(f"\n  {_rel(p)}" for p in paths[:10]))
        return 1
    text = _read(paths[0])
    clean, fns = functions(text)
    items = [(a, b, f"{name}()") for name, a, b in fns]
    items += [(i, _type_end(clean, i), f"{m[1]} {m[2]}") for i, line in enumerate(clean, 1) if (m := ANY_TYPE.match(line))]
    items = [it for it in sorted(items) if not args.find or args.find.lower() in it[2].lower()]
    print(f"{_rel(paths[0])}: {len(clean)} linhas, {len(items)} itens")
    for a, b, name in items[:args.max]:
        print(f"  {a}-{b} {name}")
    if len(items) > args.max:
        print(f"  ... +{len(items) - args.max}; use --find")
    return 0


def _definitions(path: Path, symbol: str) -> list[tuple[Path, int, int]]:
    """Corpos cujo nome termina no simbolo pedido (Classe::metodo aceita so aquela classe)."""
    text = _read(path)
    short = symbol.split("::")[-1]
    if short not in text:
        return []
    clean, fns = functions(text)
    out = [(path, a, b) for name, a, b in fns if name == symbol or name.endswith("::" + symbol)]
    if "::" not in symbol:
        pattern = type_pattern(symbol)
        out += [(path, i, _type_end(clean, i)) for i, line in enumerate(clean, 1) if pattern.search(line)]
    return out


def _find(symbol: str, files: list[Path]) -> list[tuple[Path, int, int]]:
    with ThreadPoolExecutor(max_workers=8) as pool:
        found = [d for part in pool.map(lambda p: _definitions(p, symbol), files) for d in part]
    return sorted(found, key=lambda d: (is_test(_rel(d[0])), _rel(d[0]), d[1]))


def _print_body(path: Path, first: int, last: int, limit: int) -> None:
    lines = _read(path).split("\n")
    first = _with_comment(lines, first)
    print(f"== {_rel(path)}:{first}-{last}")
    stop = min(last, first + limit - 1)
    for i in range(first, stop + 1):
        print(f"{i}\t{_clip(lines[i - 1])}")
    if stop < last:
        print(f"... +{last - stop} linhas; use --max")


def cmd_show(args: argparse.Namespace) -> int:
    files: list[Path] = []
    missing = 0
    for symbol in args.symbols:
        where, _, name = symbol.rpartition("@")   # simbolo@arquivo: procura so ali
        scope = _resolve(name) if where else files or iter_files(code_roots("engine", "apps", "tests"), CPP_EXTS)
        files = files if where else scope
        found = _find(where or symbol, scope)
        if not found:
            print(f"'{symbol}': sem definicao com corpo")
            missing += 1
        for path, first, last in found[:args.each]:
            if args.sig:
                print(f"{_rel(path)}:{first}-{last}: {_clip(_read(path).split(chr(10))[first - 1].strip())}")
            else:
                _print_body(path, first, last, args.max)
        if len(found) > args.each:
            print(f"'{symbol}': +{len(found) - args.each} em " + ", ".join(f"{_rel(p)}:{a}" for p, a, _ in found[args.each:args.each + 6]))
    return 1 if missing else 0


def _changed_lines(diff: str) -> dict[str, list[int]]:
    """Linhas novas ou trocadas de cada arquivo, pela numeracao atual. Trecho so apagado conta a linha onde estava."""
    out: dict[str, list[int]] = {}
    name = ""
    for line in diff.splitlines():
        if line.startswith("+++ "):
            name = line[6:] if line.startswith("+++ b/") else ""
        elif name and (m := re.match(r"@@ -\S+ \+(\d+)(?:,(\d+))? @@", line)):
            start, count = int(m[1]), int(m[2] or 1)
            out.setdefault(name, []).extend(range(start, start + max(count, 1)))
    return out


def cmd_changed(args: argparse.Namespace) -> int:
    diff = subprocess.run(["git", "diff", "-U0", args.base, "--", *args.paths], cwd=ROOT, capture_output=True, text=True,
                          encoding="utf-8", errors="replace", check=True).stdout
    for name, lines in _changed_lines(diff).items():
        path = ROOT / name
        touched: Counter[str] = Counter()
        if path.suffix in CPP_EXTS and path.exists():
            fns = functions(_read(path))[1]
            for line in lines:
                touched[next((f"{n}:{a}" for n, a, b in fns if a <= line <= b), "(fora de funcao)")] += 1
        detail = ", ".join(f"{fn} ({n})" for fn, n in touched.most_common(8))
        more = f", +{len(touched) - 8} funcoes" if len(touched) > 8 else ""
        print(f"{name}: {len(lines)} linhas" + (f" | {detail}{more}" if detail else ""))
    return 0


BAD = re.compile(r"\b(?:fatal )?error [A-Z]+\d+|\berror:|\bLNK\d{4}: |\[ ?FAIL|\bFAIL(?:ED)?\b|FALHOU|\*\*\*(?:Failed|Exception|Timeout)|Traceback|PIOROU|AddressSanitizer|0xc0000", re.I)
GOOD_ZERO = re.compile(r"\b0 (?:falhas|failures|failed|erros?|errors?)\b|\b0 tests failed", re.I)
TOTAL = re.compile(r"tests? passed|\b\d+ (?:falhas|failed|testes|checks)\b|\bbuild rc \d+|pioras: \d+|Total Test time", re.I)


def summarize_log(text: str, limit: int) -> tuple[list[str], list[str], int]:
    """(falhas sem repeticao e sem caminho comprido, linhas de total, falhas distintas)."""
    seen: Counter[str] = Counter()
    totals: list[str] = []
    for raw in text.splitlines():
        line = re.sub(r"\s*\[[^\]]*\.vcxproj\]?.*$", "", raw).strip()
        line = re.sub(r"[A-Za-z]:\\[^:(\"]*?EXPERIMENTAL\\", "", line)
        if BAD.search(line) and not GOOD_ZERO.search(line):
            seen[line[:240]] += 1
        elif TOTAL.search(line):
            totals.append(line[:200])
    return [f"{line}" + (f"  (x{n})" if n > 1 else "") for line, n in list(seen.items())[:limit]], totals[-6:], len(seen)


def cmd_log(args: argparse.Namespace) -> int:
    path = Path(args.file)
    if not path.is_file():
        print(f"ERRO: log nao encontrado: {path}")
        return 2
    raw = path.read_bytes()
    text = raw.decode("utf-8", errors="replace").replace("\r\n", "\n")
    bad, totals, distinct = summarize_log(text, args.max)
    print(f"{path.name}: {text.count(chr(10))} linhas, {distinct} falhas distintas")
    for line in bad + ["--"] * bool(totals) + totals:
        print(f"  {line}")
    if distinct > len(bad):
        print(f"  ... +{distinct - len(bad)} falhas; use --max")
    if not distinct and not totals:   # log cortado no meio nao pode parecer sucesso
        print("  AVISO: nenhum total encontrado; o log pode estar incompleto. Fim do arquivo:")
        for line in [ln for ln in text.splitlines() if ln.strip()][-3:]:
            print(f"  {_clip(line.strip())}")
    return 1 if distinct else 0


def register(sub: argparse._SubParsersAction) -> None:
    p = sub.add_parser("outline", help="Mapa de um arquivo: tipos e funcoes com a faixa de linhas")
    p.add_argument("file")
    p.add_argument("--find", help="So os nomes que contem este texto")
    p.add_argument("--max", type=int, default=120)
    p.set_defaults(func=cmd_outline)
    p = sub.add_parser("show", help="Corpo de funcoes e tipos pelo nome (Classe::metodo ou nome@arquivo)")
    p.add_argument("symbols", nargs="+")
    p.add_argument("--sig", action="store_true", help="So a primeira linha de cada um")
    p.add_argument("--max", type=int, default=90, help="Linhas por corpo")
    p.add_argument("--each", type=int, default=2, help="Definicoes mostradas por nome")
    p.set_defaults(func=cmd_show)
    p = sub.add_parser("changed", help="Funcoes tocadas pelas mudancas, no lugar do diff inteiro")
    p.add_argument("paths", nargs="*")
    p.add_argument("--base", default="HEAD")
    p.set_defaults(func=cmd_changed)
    p = sub.add_parser("log", help="Resumo de log de build ou teste: so falhas e totais")
    p.add_argument("file")
    p.add_argument("--max", type=int, default=20)
    p.set_defaults(func=cmd_log)
