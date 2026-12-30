#!/usr/bin/env python3
"""Modulo de UI/UX do mge_bot: ui-contrast, ui-lint e ui-i18n (stdlib puro)."""

from __future__ import annotations

import argparse
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
CPP_EXTS = {".hpp", ".h", ".cpp"}
LINT_EXCLUDE = {"ui_tokens.hpp", "ui_style.hpp", "ThemeTokens.hpp", "ThemePalette.hpp"}


def _srgb_lin(c: float) -> float:
    c = max(0.0, min(1.0, c))
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def _blend(fg: list[float], bg: list[float]) -> list[float]:
    a = fg[3] if len(fg) > 3 else 1.0
    if a >= 0.999:
        return fg[:3]
    return [fg[i] * a + bg[i] * (1.0 - a) for i in range(3)]


def _lum(rgb: list[float]) -> float:
    return 0.2126 * _srgb_lin(rgb[0]) + 0.7152 * _srgb_lin(rgb[1]) + 0.0722 * _srgb_lin(rgb[2])


def _contrast(fg: list[float], bg: list[float]) -> float:
    l1, l2 = _lum(_blend(fg, bg)), _lum(bg[:3])
    return (max(l1, l2) + 0.05) / (min(l1, l2) + 0.05)


def _parse_floats(raw: str) -> list[float]:
    return [float(x.rstrip("fF")) for x in re.findall(r"[-+]?\d*\.?\d+(?:[fF])?", raw)][:4]


def _load_palettes() -> list[tuple[str, dict[str, list[float]]]]:
    out: list[tuple[str, dict[str, list[float]]]] = []
    tp = ROOT / "third_party/SpriteUi/include/SpriteUi/Core/ThemePalette.hpp"
    if tp.exists():
        txt = tp.read_text(encoding="utf-8", errors="replace")
        pat = re.compile(r'\{"([^"]+)"\s*,((?:\s*\{[^}]+\}\s*,?){8})\}')
        names = ["panel", "surface", "text", "textDim", "accent", "scroll", "border", "error"]
        for name, body in pat.findall(txt):
            vecs = [_parse_floats(v) for v in re.findall(r"\{([^}]+)\}", body)]
            if len(vecs) == 8:
                out.append((f"Preset:{name}", dict(zip(names, vecs))))
    ut = ROOT / "apps/editor/ui_tokens.hpp"
    if ut.exists():
        txt = ut.read_text(encoding="utf-8", errors="replace")
        toks = {k: _parse_floats(v) for k, v in re.findall(r'\{"(\w+)",\s*"[^"]+",\s*\{([^}]+)\}\}', txt)}
        if "panel" in toks and "text" in toks:
            toks.setdefault("border", toks.get("divider", [0.2, 0.24, 0.3, 1.0]))
            toks.setdefault("surface", toks.get("field", toks["panel"]))
            out.append(("ui_tokens.hpp", toks))
    return out


def _load_json_themes() -> list[tuple[str, dict[str, list[float]]]]:
    out: list[tuple[str, dict[str, list[float]]]] = []
    tdir = ROOT / "assets/themes"
    if not tdir.is_dir():
        return out
    for p in sorted(tdir.glob("*.json")):
        try:
            data = json.loads(p.read_text(encoding="utf-8", errors="replace"))
        except (OSError, json.JSONDecodeError):
            continue
        cols = data.get("colors", {})
        mapped: dict[str, list[float]] = {}
        pairs = [("panel", ("bg", "WindowBg")), ("surface", ("surface", "FrameBg")),
                 ("text", ("text", "Text")), ("textDim", (None, "TextDisabled")),
                 ("accent", ("accent", "CheckMark")), ("border", ("border", "Border"))]
        for dst, (k1, k2) in pairs:
            val = data.get(k1) if k1 else None
            if not isinstance(val, list):
                val = cols.get(k2)
            if isinstance(val, list) and len(val) >= 3:
                mapped[dst] = [float(x) for x in val[:4]]
        if "panel" in mapped and "text" in mapped:
            out.append((f"Theme:{p.name}", mapped))
    return out


def cmd_ui_contrast(_args: argparse.Namespace) -> int:
    sources = _load_palettes() + _load_json_themes()
    if not sources:
        print("Nenhuma paleta ou tema encontrado.")
        return 1
    checks = [("text", "panel", 4.5), ("text", "surface", 4.5), ("textDim", "panel", 4.5),
              ("error", "panel", 4.5), ("heading", "panel", 4.5),
              ("accent", "panel", 3.0), ("border", "panel", 3.0)]
    fails = 0
    print("=== UI CONTRAST (WCAG 2.2) ===")
    for src, pal in sources:
        bad = []
        for fg_k, bg_k, req in checks:
            if fg_k in pal and bg_k in pal:
                r = _contrast(pal[fg_k], pal[bg_k])
                if r < req:
                    bad.append(f"{fg_k}/{bg_k}={r:.2f}<{req:.1f}")
        fails += len(bad)
        status = "OK" if not bad else "FAIL: " + ", ".join(bad)
        print(f"  {src:<22} {status}")
    return 1 if fails else 0


def _iter_editor_cpp() -> list[Path]:
    base = ROOT / "apps/editor"
    if not base.is_dir():
        return []
    out = []
    for p in sorted(base.rglob("*")):
        if not p.is_file() or p.suffix not in CPP_EXTS:
            continue
        if "tests" in p.relative_to(base).parts or p.name in LINT_EXCLUDE:
            continue
        out.append(p)
    return out


def cmd_ui_lint(args: argparse.Namespace) -> int:
    re_col = re.compile(r"\b(?:Rgb|Vec4)\s*\{[^}]*\d|#[0-9a-fA-F]{6,8}\b")
    re_hit = re.compile(r"\b(?:k?BtnH|btnH|buttonH|k?RowH|rowH|k?ControlH|controlH)\s*=\s*(\d+(?:\.\d+)?)")
    re_grid = re.compile(r"\b\w*(?:[Pp]adding|[Mm]argin|[Gg]ap|[Ss]pacing|[Rr]adius)\s*=\s*(\d+(?:\.\d+)?)")
    hits: list[str] = []
    for p in _iter_editor_cpp():
        rel = p.relative_to(ROOT).as_posix()
        for idx, line in enumerate(p.read_text(encoding="utf-8", errors="replace").splitlines(), 1):
            s = line.split("//", 1)[0]
            if re_col.search(s):
                hits.append(f"{rel}:{idx}: cor literal solta")
            for m in re_hit.finditer(s):
                if 0 < float(m.group(1)) < 24.0:
                    hits.append(f"{rel}:{idx}: alvo < 24px ({m.group(1)})")
            for m in re_grid.finditer(s):
                v = float(m.group(1))
                if v > 0 and abs(v % 4.0) > 1e-3:
                    hits.append(f"{rel}:{idx}: medida fora do grid 4/8 ({m.group(1)})")
    print(f"=== UI LINT ({len(hits)} achados) ===")
    for item in hits[:args.limit]:
        print(" ", item)
    if len(hits) > args.limit:
        print(f"  ... +{len(hits) - args.limit} ocultos (use --limit)")
    return 1 if hits else 0


def cmd_ui_i18n(_args: argparse.Namespace) -> int:
    pat = re.compile(r'\bT\("((?:[^"\\]|\\.)+)"\)')
    keys: set[str] = set()
    for p in _iter_editor_cpp():
        if p.name.startswith("selftest") or p.name.endswith(("_test.cpp", "_tests.cpp")) or "tests" in p.relative_to(ROOT).parts:
            continue
        for line in p.read_text(encoding="utf-8", errors="replace").splitlines():
            code = line.split("//", 1)[0]
            for raw in pat.findall(code):
                keys.add(raw.replace('\\"', '"').replace("\\\\", "\\"))
    langs = [ROOT / "assets/lang/pt-BR.json", ROOT / "assets/lang/es.json"]
    missing_total = 0
    print(f"=== UI I18N ({len(keys)} chaves T(...) em apps/editor) ===")
    for lp in langs:
        if not lp.exists():
            print(f"  {lp.name}: arquivo ausente")
            continue
        data = json.loads(lp.read_text(encoding="utf-8", errors="replace"))
        strings = data.get("strings", data)
        miss = sorted(k for k in keys if k not in strings)
        long_tr = sorted((k, strings[k]) for k in keys if k in strings and len(k) >= 4 and len(strings[k]) > len(k) * 1.4)
        missing_total += len(miss)
        print(f"  {lp.name}: faltando={len(miss)}, >40% mais longas={len(long_tr)}")
        for k in miss[:10]:
            print(f"    [MISSING] {k}")
        for k, v in long_tr[:5]:
            pct = int((len(v) / len(k) - 1.0) * 100)
            print(f"    [+{pct}%] {k!r} -> {v!r}")
    return 1 if missing_total else 0


def register(sub: argparse._SubParsersAction[argparse.ArgumentParser]) -> None:
    p1 = sub.add_parser("ui-contrast", help="Valida contraste WCAG 2.2 das paletas e temas")
    p1.set_defaults(func=cmd_ui_contrast)
    p2 = sub.add_parser("ui-lint", help="Detecta cores soltas, alvos <24px e medidas fora do grid 4/8")
    p2.add_argument("--limit", type=int, default=30, help="Maximo de achados exibidos")
    p2.set_defaults(func=cmd_ui_lint)
    p3 = sub.add_parser("ui-i18n", help="Audita chaves T(...) faltantes e traducoes >40%% mais longas")
    p3.set_defaults(func=cmd_ui_i18n)
