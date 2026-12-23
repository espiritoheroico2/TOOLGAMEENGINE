#!/usr/bin/env python3
"""Roteiro de desempenho do ToolEngine (Q-158/Q-159): roda o editor sem janela por API e compara com a rodada anterior.

Para cada API (padrao d3d12 e vulkan) grava um roteiro de console (perf.snapshot, cull.stats, perf.sweep, perf.soak),
roda `ToolEditor.exe --project <pasta> --scene <nome> --api <api> --console-script <arquivo>`, guarda a saida bruta e o JSON
em <out>/<api>/run_<data>.json e mostra a diferenca contra o run_*.json anterior da mesma API (so a biblioteca padrao).

Exemplo:
  python tools/perf_roteiro.py --project "C:\\Meu Jogo" --scene main --frames 120 --soak 60
Tabela base do doc 76 sec. 6 (Q-189), um comando so (1080p, uma vista, qualidade maxima, sem FSR, D3D12 e Vulkan):
  python tools/perf_roteiro.py --baseline --project "%LOCALAPPDATA%\\Temp\\mj2_rt" --ecs-n 10000
Troca de VSync em janela, medindo a troca e o regime separados (grava so em --out):
  python tools/perf_roteiro.py --trocas --project "C:\\Meu Jogo" --scene Main
Saida: codigo 0 se todas as APIs rodaram; 1 se alguma falhou ou passou do tempo; nada e gravado no projeto, so em --out.
"""
import argparse
import datetime
import json
import os
import subprocess
import sys
import threading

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
        key = {"perf.snapshot": "snapshot", "perf.sweep": "sweep", "cull.stats": "cull", "perf.soak": "soak", "perf.bench": "bench"}.get(name)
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


# ---- modo --baseline (Q-189): tabela base do doc 76. Qualidade maxima = preset.perf all + tier 3 + RT em resolucao cheia, sem FSR.
MAX_QUALITY = ["preset.perf all", "settings.set tier 3", "settings.set fsr1 false", "settings.set fsr4 false", "settings.set frameGen false",
               "settings.set rtScale 0", "settings.set rtDenoise true", "settings.set rtTemporal true"]


def baseline_variants(args):
    """(nome, cena, linhas de preparo, args extras). GI LP = rtBackend 1; GI DXR = rtBackend 2 (RayQuery). ecs/ecsf rodam na cena sem Bistro.
    "test ecs" nao existe no roteiro (comando legado so no Console interativo): vira --ecs-mover N (sem fisica) e --ecs N (esferas com fisica)."""
    lp = ["settings.set rtBackend 1", "feature.on rt.gi"]
    return [("bistro_lp", args.scene, lp, []), ("bistro_dxr", args.scene, ["settings.set rtBackend 2", "feature.on rt.gi"], []),
            ("ecs", args.ecs_scene, lp + ["wait 300"], ["--ecs-mover", str(args.ecs_n)]),
            ("ecsf", args.ecs_scene, lp + ["wait 300"], ["--ecs", str(args.ecs_n)])]


def baseline_script(setup, frames):
    return "\n".join(["# gerado por tools/perf_roteiro.py --baseline", "wait 30"] + MAX_QUALITY + setup + ["wait 90", "perf.snapshot %d" % frames, "perf.bench %d" % frames]) + "\n"


def row_of(run):
    s, b = run.get("snapshot") or {}, run.get("bench") or {}
    top = " ".join("%s=%.2f" % (z["name"], z["avgMs"]) for z in (s.get("gpuTop") or [])[:5])
    f = lambda v, d=2: "n/a" if v is None else ("%.*f" % (d, v))
    cov = s.get("gpuCoverage")
    return "| %s | %s | %s | %s | %s | %s | %s | %s | %s | %s |" % (run["api"], run["variant"], f(s.get("fps"), 1), f(s.get("avgMs")), f(s.get("p99Ms")), f(s.get("cpuWorkMs")),
                                                                f(s.get("gpuFrameMs")), f(s.get("gpuMs")), "n/a" if cov is None else "%.0f%%" % (cov * 100), top or "n/a")


def run_baseline(args, stamp):
    ok, rows = True, []
    for api in [a.strip() for a in args.apis.split(",") if a.strip()]:
        out_dir = os.path.join(args.out, "baseline_" + stamp, api)
        os.makedirs(out_dir, exist_ok=True)
        for name, scene, setup, extra in baseline_variants(args):
            script = os.path.join(out_dir, "%s.txt" % name)
            with open(script, "w", encoding="utf-8") as fh:
                fh.write(baseline_script(setup, args.frames))
            cmd = [args.exe, "--project", args.project, "--scene", scene, "--api", api, "--ui-gpu", "--bench-render", args.res, "--console-script", script] + extra   # --ui-gpu: sem ele o SDL_RenderPresent do headless para a CPU ~6 ms e a GPU fica ociosa (Q-188)
            print("== %s %s: %s" % (api, name, " ".join(cmd)))
            try:
                p = subprocess.run(cmd, capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=args.timeout or 600)
                text, code = p.stdout, p.returncode
            except subprocess.TimeoutExpired as e:
                print("  tempo esgotado"); ok = False; continue
            with open(os.path.join(out_dir, "%s.out.txt" % name), "w", encoding="utf-8") as fh:
                fh.write(text)
            run = parse_output(text)
            run.update({"api": api, "variant": name})
            if code != 0 or run["errors"] or run.get("snapshot") is None:
                ok = False
                print("  FALHOU exit %d %s" % (code, run["errors"][:3]))
            rows.append(row_of(run))
            print(rows[-1])
    head = ["| API | Cena | fps | avg ms | p99 ms | cpu work ms | GPU quadro ms | GPU soma zonas ms | cobertura | top zonas (ms) |", "|---|---|---|---|---|---|---|---|---|---|"]
    table = "\n".join(head + rows)
    print("\nBaseline %s (%s, ecs N=%d, %d quadros):\n%s" % (stamp, args.res, args.ecs_n, args.frames, table))
    with open(os.path.join(args.out, "baseline_%s.md" % stamp), "w", encoding="utf-8") as fh:
        fh.write(table + "\n")
    return ok


# ---- modo --trocas: o Vulkan recria a swapchain ao trocar o VSync; medir logo depois mistura o engasgo com o regime.
# Usa o editor em janela (--console-server): com --console-script ele fica sem janela e o VSync e ignorado.
TROCAS = ("on", "off", "on", "off")


def medir_trocas(args, api):
    import bench_open_editor as b
    editor_dir = os.path.dirname(os.path.abspath(args.exe))
    settings = os.path.join(editor_dir, "editor_settings.json")
    antes = None
    if os.path.isfile(settings):
        with open(settings, "rb") as fh:
            antes = fh.read()
    proc = subprocess.Popen([args.exe, "--project", args.project, "--scene", args.scene, "--api", api, "--console-server"],
                            cwd=editor_dir, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    relogio = threading.Timer(args.timeout or 180, proc.kill)
    relogio.start()
    try:
        sess = b.wait_for_session(proc.pid, proc, 90)[1]
        with b.PipeClient(sess["pipe"], sess["token"]) as c:
            bench = lambda n: c.send("perf.bench %d orbit=0" % n)
            c.send("feature.set vsync off")
            c.send("feature.set fpsLimit unlimited")
            bench(args.descarte)
            for v in TROCAS:
                c.send("feature.set vsync %s" % v)
                yield v, "troca", bench(args.curtos)
                bench(args.descarte)   # descartado
                yield v, "regime", bench(args.frames)
    finally:
        relogio.cancel()
        b.terminate_process(proc)
        if antes is not None:
            with open(settings, "wb") as fh:
                fh.write(antes)
        elif os.path.isfile(settings):
            os.remove(settings)


def run_trocas(args, stamp):
    ok = True
    rows = ["| API | VSync | fase | fps | p50 ms | p99 ms |", "|---|---|---|---|---|---|"]
    for api in [a.strip() for a in args.apis.split(",") if a.strip()]:
        try:
            for v, fase, d in medir_trocas(args, api):
                rows.append("| %s | %s | %s | %.1f | %.2f | %.2f |" % (api, v, fase, d["fps"], d["p50Ms"], d["p99Ms"]))
        except Exception as e:
            print("%s: FALHOU %r" % (api, e))
            ok = False
    table = "\n".join(rows)
    print(table)
    os.makedirs(args.out, exist_ok=True)
    with open(os.path.join(args.out, "trocas_%s.md" % stamp), "w", encoding="utf-8") as fh:
        fh.write(table + "\n")
    return ok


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
    ap.add_argument("--scene", default="teste", help="nome da cena (Bistro: teste)")
    ap.add_argument("--baseline", action="store_true", help="tabela base do doc 76 sec. 6 (1080p, qualidade maxima, GI LP/DXR, bistro/ecs/ecsf)")
    ap.add_argument("--trocas", action="store_true", help="liga/desliga o VSync e mede troca e regime separados (abre janela)")
    ap.add_argument("--curtos", type=int, default=60, help="--trocas: quadros medidos logo apos cada troca")
    ap.add_argument("--descarte", type=int, default=120, help="--trocas: quadros descartados entre a troca e o regime")
    ap.add_argument("--ecs-n", type=int, default=10000, help="N de test ecs/ecsf no --baseline (10000: o de BOOK.md)")
    ap.add_argument("--ecs-scene", default="Main", help="cena de test ecs/ecsf no --baseline (sem Bistro)")
    ap.add_argument("--res", default="1920x1080", help="resolucao da vista no --baseline (--bench-render)")
    ap.add_argument("--exe", default=os.path.join(ROOT, "Projeto Final", "ToolEditor.exe"))
    ap.add_argument("--apis", default="d3d12,vulkan")
    ap.add_argument("--frames", type=int, default=120, help="quadros por medicao (10..3600; --baseline usa 300 se nao informado)")
    ap.add_argument("--soak", type=int, default=60, help="segundos do perf.soak (0 = sem soak)")
    ap.add_argument("--out", default=os.path.join(ROOT, "docs", "diag", "perf_roteiro"))
    ap.add_argument("--timeout", type=int, default=0, help="segundos por API (0 = calculado)")
    args = ap.parse_args()
    if not os.path.isfile(args.exe):
        sys.exit("executavel nao encontrado: %s" % args.exe)
    stamp = datetime.datetime.now().strftime("%Y%m%d_%H%M%S")
    if args.baseline and args.frames == 120:   # padrao do roteiro normal; a tabela base usa 300 (doc 76 sec. 1)
        args.frames = 300
    if args.trocas:
        sys.exit(0 if run_trocas(args, stamp) else 1)
    if args.baseline:
        sys.exit(0 if run_baseline(args, stamp) else 1)
    results = [run_api(args, api.strip(), stamp) for api in args.apis.split(",") if api.strip()]
    sys.exit(0 if results and all(results) else 1)


if __name__ == "__main__":
    main()
