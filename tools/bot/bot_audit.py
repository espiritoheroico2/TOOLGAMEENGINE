"""Subcomandos de auditoria do Seeker para mge_bot.py (diff-audit, sync-docs, shader-parity)."""
from __future__ import annotations

import argparse
import hashlib
import re
import subprocess
from pathlib import Path
from urllib.parse import unquote

from bot_files import CPP_EXTS, untracked

ROOT = Path(__file__).resolve().parents[2]


def _read_added_from_git(files: list[str]) -> dict[Path, list[tuple[int, str]]]:
  cmd = ["git", "-C", str(ROOT), "diff", "--unified=0", "--", *files]
  proc = subprocess.run(cmd, capture_output=True, text=True, check=False, encoding="utf-8", errors="replace")
  out: dict[Path, list[tuple[int, str]]] = {}
  cur: Path | None = None
  ln = 0
  for raw in proc.stdout.splitlines():
    if raw.startswith("+++ b/"):
      cur = ROOT / raw[6:]
      ln = 0
    elif raw.startswith("@@ ") and cur is not None:
      m = re.search(r"\+(\d+)", raw)
      ln = int(m.group(1)) if m else 0
    elif raw.startswith("+") and not raw.startswith("+++") and cur is not None:
      out.setdefault(cur, []).append((ln, raw[1:]))
      ln += 1
  return out


def _collect_diff_targets(files: list[str]) -> dict[Path, list[tuple[int, str]]]:
  if not files:
    added = _read_added_from_git([])
    news = [f for f in untracked() if Path(f).suffix in CPP_EXTS]
    return {**added, **(_collect_diff_targets(news) if news else {})}
  out: dict[Path, list[tuple[int, str]]] = {}
  for f in files:
    p = Path(f) if Path(f).is_absolute() else ROOT / f
    if p.is_file():
      lines = p.read_text(encoding="utf-8", errors="replace").splitlines()
      out[p] = [(i + 1, line) for i, line in enumerate(lines)]
  return out


def _check_pch_includes(p: Path, text: str) -> list[str]:
  if "apps/editor/" not in p.as_posix() or p.suffix != ".cpp":
    return []
  checks = [("std::vector", "<vector>"), ("std::string", "<string>"), ("std::unordered_map", "<unordered_map>")]
  warns: list[str] = []
  for sym, hdr in checks:
    if sym in text and f"#include {hdr}" not in text and '#include "editor_state.hpp"' not in text:
      warns.append(f"{p.relative_to(ROOT)}: usa {sym} sem {hdr} explicito (risco PCH)")
  return warns


def cmd_diff_audit(args: argparse.Namespace) -> int:
  targets = _collect_diff_targets(args.files)
  if not targets:
    print("diff-audit: nenhuma alteracao ou arquivo para auditar.")
    return 0
  findings: list[str] = []
  for p, items in sorted(targets.items()):
    rel = p.relative_to(ROOT) if p.is_relative_to(ROOT) else p
    if p.suffix in (".cpp", ".hpp", ".h"):
      findings.extend(_check_pch_includes(p, p.read_text(encoding="utf-8", errors="replace")))
    for ln, line in items:
      s = line.strip()
      if s.startswith("//"):
        continue
      if re.search(r"\bw\.get<\s*Transform\s*>", s) and "as_const" not in s and not s.startswith("const "):
        findings.append(f"{rel}:{ln}: get<Transform> nao-const (confira se muta epochOf<Transform>)")
      if ("->destroy(" in s or "dev.destroy(" in s) and "kNullHandle" not in s and "isNull()" not in s:
        findings.append(f"{rel}:{ln}: destroy() sem guarda isNull()/kNullHandle na mesma linha")
  for f in findings:
    print(f"[WARN] {f}")
  print(f"diff-audit: {len(targets)} arquivo(s), {len(findings)} alerta(s).")
  return 0


def _collect_md_broken_links() -> list[str]:
  docs_dir = ROOT / "docs"
  broken: list[str] = []
  pat = re.compile(r"\[[^\]]*\]\(([^)]+)\)")
  for md in sorted(docs_dir.rglob("*.md")):
    text = md.read_text(encoding="utf-8", errors="replace")
    for idx, line in enumerate(text.splitlines(), 1):
      for m in pat.finditer(line):
        raw = m.group(1).strip().split()[0]
        if raw.startswith(("http://", "https://", "mailto:", "#")):
          continue
        if raw.startswith("file:"):
          broken.append(f"{md.relative_to(ROOT)}:{idx} -> {raw} (caminho absoluto: so abre neste computador)")
          continue
        target = unquote(raw.split("#", 1)[0])
        if not target or not target.endswith(".md"):
          continue
        if not (md.parent / target).resolve().exists():
          broken.append(f"{md.relative_to(ROOT)}:{idx} -> {raw}")
  return broken


def _check_bugcout_sync() -> list[str]:
  bugcout = ROOT / "docs" / "referencia" / "BUGCOUT.md"
  if not bugcout.is_file():
    return ["BUGCOUT.md ausente"]
  bc_text = bugcout.read_text(encoding="utf-8", errors="replace")
  known = set(re.findall(r"\bBUG-\d{3}\b", bc_text))
  missing: list[str] = []
  for md in sorted((ROOT / "docs" / "processos").glob("*.md")):
    txt = md.read_text(encoding="utf-8", errors="replace")
    for bug in sorted(set(re.findall(r"\bBUG-\d{3}\b", txt))):
      if bug not in known:
        missing.append(f"{md.relative_to(ROOT)}: {bug} ausente no BUGCOUT.md")
  return missing


def cmd_sync_docs(_args: argparse.Namespace) -> int:
  errors = 0
  seeker_root = sorted((ROOT / "docs" / "seeker").glob("*.md"))
  if len(seeker_root) > 4:
    print(f"[ERRO] docs/seeker/ raiz tem {len(seeker_root)} .md (max 4): {[p.name for p in seeker_root]}")
    errors += 1
  broken = _collect_md_broken_links()
  for b in broken:
    print(f"[ERRO] Link: {b}")
  errors += len(broken)
  missing_bugs = _check_bugcout_sync()
  for m in missing_bugs:
    print(f"[WARN] {m}")
  print(f"sync-docs: seeker_root={len(seeker_root)}/4, links_quebrados={len(broken)}, bugs_sem_registro={len(missing_bugs)}")
  return 1 if errors else 0


def _sha256(p: Path) -> str:
  return hashlib.sha256(p.read_bytes()).hexdigest()


def _check_shader_mirrors() -> list[str]:
  src_dir = ROOT / "assets" / "shaders"
  dst_dir = ROOT / "Projeto Final" / "assets" / "shaders"
  if not src_dir.is_dir() or not dst_dir.is_dir():
    return []
  diffs: list[str] = []
  for src in sorted(src_dir.rglob("*")):
    if not src.is_file() or src.suffix.lower() not in (".hlsl", ".hlsli", ".glsl"):
      continue
    rel = src.relative_to(src_dir)
    dst = dst_dir / rel
    if dst.is_file() and _sha256(src) != _sha256(dst):
      diffs.append(f"{rel.as_posix()} difere entre assets/shaders e Projeto Final/assets/shaders")
  return diffs


def _check_hlsl_out_and_cbuffers() -> tuple[list[str], list[str]]:
  out_warns: list[str] = []
  cb_info: list[str] = []
  shader_dir = ROOT / "assets" / "shaders" / "hlsl"
  if not shader_dir.is_dir():
    return out_warns, cb_info
  cb_pat = re.compile(r"cbuffer\s+(\w+)\s*(?::\s*register\([^)]+\))?\s*\{([^}]*)\}", re.S)
  for f in sorted(shader_dir.rglob("*.hlsl*")):
    txt = f.read_text(encoding="utf-8", errors="replace")
    rel = f.relative_to(ROOT).as_posix()
    for m in cb_pat.finditer(txt):
      fields = [ln.strip() for ln in m.group(2).splitlines() if ln.strip() and not ln.strip().startswith("//")]
      cb_info.append(f"{rel}: cbuffer {m.group(1)} ({len(fields)} campos)")
    lines = txt.splitlines()
    for idx, line in enumerate(lines, 1):
      if "out " in line and "(" in line and "// out-init: ok" not in line:
        window = lines[idx:idx + 8]
        ret_off = next((k for k, w in enumerate(window) if "return false" in w), None)
        if ret_off is None:
          continue
        sig = " ".join(lines[idx - 1:idx + 2])
        out_params = re.findall(r"\bout\s+[\w<>]+\s+(\w+)", sig)
        body = "\n".join(window[:ret_off + 1])
        if out_params and all(re.search(rf"\b{re.escape(p)}\s*(?:\.\w+\s*)?=", body) for p in out_params):
          continue
        out_warns.append(f"{rel}:{idx}: possivel 'out' antes de return false")
  return out_warns, cb_info


def cmd_shader_parity(_args: argparse.Namespace) -> int:
  diffs = _check_shader_mirrors()
  out_warns, cb_info = _check_hlsl_out_and_cbuffers()
  for d in diffs:
    print(f"[ERRO] Espelho divergente: {d}")
  for w in out_warns:
    print(f"[WARN] {w}")
  print(f"shader-parity: espelhos_divergentes={len(diffs)}, out_warns={len(out_warns)}, cbuffers={len(cb_info)}")
  return 1 if diffs else 0


def register(sub: argparse._SubParsersAction[argparse.ArgumentParser]) -> None:
  p1 = sub.add_parser("diff-audit", help="Audita diff/arquivos C++ contra epochOf, destroy e PCH")
  p1.add_argument("files", nargs="*", help="Arquivos opcionais (padrao: git diff)")
  p1.set_defaults(func=cmd_diff_audit)

  p2 = sub.add_parser("sync-docs", help="Valida links .md em docs/, trava de docs/seeker/ e BUGCOUT.md")
  p2.set_defaults(func=cmd_sync_docs)

  p3 = sub.add_parser("shader-parity", help="Compara espelhos de shaders, out-init e cbuffers HLSL")
  p3.set_defaults(func=cmd_shader_parity)
