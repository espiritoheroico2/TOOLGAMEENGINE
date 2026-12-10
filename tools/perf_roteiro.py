#!/usr/bin/env python3
"""Roteiro de desempenho do ToolEngine (Q-158/Q-159): roda o editor sem janela por API e compara com a rodada anterior.

Para cada API (padrao d3d12 e vulkan) grava um roteiro de console (perf.snapshot, cull.stats, perf.sweep, perf.soak),
roda `ToolEditor.exe --project <pasta> --scene <nome> --api <api> --console-script <arquivo>`, guarda a saida bruta e o JSON
em <out>/<api>/run_<data>.json e mostra a diferenca contra o run_*.json anterior da mesma API (so a biblioteca padrao).

Exemplo:
  python tools/perf_roteiro.py --project "C:\\Meu Jogo" --scene main --frames 120 --soak 60
Saida: codigo 0 se todas as APIs rodaram; 1 se alguma falhou ou passou do tempo; nada e gravado no projeto, so em --out.
"""
import argparse
import datetime
import json
import os
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def build_script(frames, soak):
    lines = ["# gerado por tools/perf_roteiro.py", "wait 30", "perf.snapshot %d" % frames, "cull.stats", "perf.sweep %d" % frames]
    if soak > 0:
        lines.append("perf.soak %d" % soak)
    return "\n".join(lines) + "\n"


def parse_output(text):
    """Cada comando do roteiro imprime '> linha', a resposta e, se houver dados, '#json {...}'."""
    cmds, cur = [], None
    for raw in text.splitlines():
        if raw.startswith("> "):
            cur = {"line": raw[2:], "text": [], "json": None}
            cmds.append(cur)
        elif cur is not None and raw.startswith("#json "):
            try:
                cur["json"] = json.loads(raw[6:])
            except ValueError:
                pass
        elif cur is not None:
            cur["text"].append(raw)
    out = {"errors": []}
    for c in cmds:
        name = c["line"].split()[0] if c["line"].split() else ""
        body = "\n".join(c["text"])
        if body.startswith("ERRO:"):
            out["errors"].append("%s: %s" % (c["line"], body))
        key = {"perf.snapshot": "snapshot", "perf.sweep": "sweep", "cull.stats": "cull", "perf.soak": "soak"}.get(name)
        if key:
            out[key] = c["json"]
    return out


def flat(run):
    """Numeros comparaveis: nome -> valor (menor e melhor em todos, menos fps)."""
    f = {}
    s = run.get("snapshot") or {}
    for k in ("fps", "avgMs", "p99Ms", "cpuWorkMs", "gpuMs", "vramMB"):
        if s.get(k) is not None:
            f["snapshot." + k] = s[k]
    # contadores novos (RT de dois niveis, CSM, fisica): menor e melhor, exceto physSimRatio (1.0 = tempo real); nulos ficam de fora
    for k in ("blasBuilds", "tlasBuilds", "tlasRefits", "bvhBuilds", "bvhRefits", "csmRendered", "csmDeferred", "physSteps", "physStretch", "physSimRatio", "physLimit"):
        if s.get(k) is not None:
            f["snapshot." + k] = s[k]
    for st in (run.get("sweep") or {}).get("steps", []):
        f["sweep.%s.avgMs" % st["feature"]] = st["avgMs"]
        f["sweep.%s.deltaMs" % st["feature"]] = st["deltaMs"]
    k = run.get("soak") or {}
    for n in ("over25PerMin", "over167PerMin", "worstMs", "avgMs"):
        if n in k:
            f["soak." + n] = k[n]
    if "ramStartMB" in k:
        f["soak.ramGrowthMB"] = k["ramEndMB"] - k["ramStartMB"]
    if k.get("vramStartMB") is not None:
        f["soak.vramGrowthMB"] = k["vramEndMB"] - k["vramStartMB"]
    c = run.get("cull") or {}
    for n in ("cpuDrawn", "gpuVisible", "emVisibleInstances", "drawCalls"):
        if c.get(n) is not None:
            f["cull." + n] = c[n]
    return f


def diff_runs(prev, cur):
    a, b = flat(prev), flat(cur)
    rows = []
    for k in sorted(b):
        if k in a:
            d = b[k] - a[k]
            pct = (d / a[k] * 100.0) if abs(a[k]) > 1e-9 else 0.0
            rows.append((k, a[k], b[k], d, pct))
    return rows


def previous_run(api_dir, current_name):
    names = sorted(n for n in os.listdir(api_dir) if n.startswith("run_") and n.endswith(".json") and n != current_name)
    return os.path.join(api_dir, names[-1]) if names else None


def run_api(args, api, stamp):
    api_dir = os.path.join(args.out, api)
    os.makedirs(api_dir, exist_ok=True)
    script = os.path.join(api_dir, "roteiro_%s.txt" % stamp)
    with open(script, "w", encoding="utf-8") as fh:
        fh.write(build_script(args.frames, args.soak))
    cmd = [args.exe, "--project", args.project, "--scene", args.scene, "--api", api, "--console-script", script]
    timeout = args.timeout or (300 + args.soak * 2 + args.frames * 20 / 60)
    print("== %s: %s" % (api, " ".join(cmd)))
    try:
        p = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=timeout)
    except subprocess.TimeoutExpired:
        print("  tempo esgotado (%ds)" % timeout)
        return False
    raw_name = "run_%s.txt" % stamp
    with open(os.path.join(api_dir, raw_name), "w", encoding="utf-8") as fh:
        fh.write(p.stdout)
    run = parse_output(p.stdout)
    run.update({"api": api, "scene": args.scene, "time": stamp, "exitCode": p.returncode})
    json_name = "run_%s.json" % stamp
    prev = previous_run(api_dir, json_name)
    with open(os.path.join(api_dir, json_name), "w", encoding="utf-8") as fh:
        json.dump(run, fh, indent=1)
    ok = p.returncode == 0 and not run["errors"] and run.get("snapshot") is not None
    print("  exit %d, %d erro(s), saidas em %s" % (p.returncode, len(run["errors"]), api_dir))
    for e in run["errors"]:
        print("  " + e)
    if not ok and p.stderr:
        print("  stderr: " + p.stderr.strip()[-400:])
    if prev:
        with open(prev, encoding="utf-8") as fh:
            rows = diff_runs(json.load(fh), run)
        print("  contra %s (anterior -> agora, variacao):" % os.path.basename(prev))
        for k, x, y, d, pct in rows:
            print("    %-34s %10.2f -> %10.2f  %+9.2f (%+.1f%%)" % (k, x, y, d, pct))
    else:
        print("  sem rodada anterior para comparar")
    return ok


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--project", required=True, help="pasta do projeto")
    ap.add_argument("--scene", required=True, help="nome da cena")
    ap.add_argument("--exe", default=os.path.join(ROOT, "Projeto Final", "ToolEditor.exe"))
    ap.add_argument("--apis", default="d3d12,vulkan")
    ap.add_argument("--frames", type=int, default=120, help="quadros por medicao (10..3600)")
    ap.add_argument("--soak", type=int, default=60, help="segundos do perf.soak (0 = sem soak)")
    ap.add_argument("--out", default=os.path.join(ROOT, "docs", "diag", "perf_roteiro"))
    ap.add_argument("--timeout", type=int, default=0, help="segundos por API (0 = calculado)")
    args = ap.parse_args()
    if not os.path.isfile(args.exe):
        sys.exit("executavel nao encontrado: %s" % args.exe)
    stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    results = [run_api(args, api.strip(), stamp) for api in args.apis.split(",") if api.strip()]
    sys.exit(0 if results and all(results) else 1)


if __name__ == "__main__":
    main()
