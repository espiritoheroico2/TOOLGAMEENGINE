#!/usr/bin/env python3
"""Benchmark the full open ToolEditor (Scene View visible, GPU UI + GPU timers) via --console-server.

Stdlib only; reuses the session discovery and named-pipe JSON protocol from tools/console_client.py.
Backs up Projeto Final/editor_settings.json before launch and always restores it in finally.
"""
import argparse
import json
import os
import shutil
import subprocess
import sys
import tempfile
import time


def repo_root():
    return os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def session_dir():
    base = os.environ.get("LOCALAPPDATA") or os.path.expanduser("~")
    return os.path.join(base, "ToolEngine", "console")


def wait_for_session(pid, proc, timeout_s=60.0):
    path = os.path.join(session_dir(), f"session-{pid}.json")
    deadline = time.monotonic() + timeout_s
    while time.monotonic() < deadline:
        rc = proc.poll()
        if rc is not None:
            raise RuntimeError(f"ToolEditor exited early with code {rc} before opening console session")
        if os.path.isfile(path):
            try:
                with open(path, "r", encoding="utf-8") as f:
                    data = json.load(f)
                if data.get("pid") == pid and data.get("pipe") and data.get("token"):
                    return path, data
            except (OSError, ValueError):
                pass
        time.sleep(0.1)
    raise TimeoutError(f"Timed out after {timeout_s:.1f}s waiting for {path}")


def open_pipe(name, tries=120):
    last = None
    for _ in range(tries):
        try:
            return open(name, "r+b", buffering=0)
        except OSError as e:
            last = e
            time.sleep(0.05)
    raise OSError(f"Failed to open pipe {name}: {last}")


def read_line(f):
    buf = bytearray()
    while True:
        ch = f.read(1)
        if not ch:
            return None if not buf else buf.decode("utf-8", "replace")
        if ch == b"\n":
            return buf.decode("utf-8", "replace")
        buf += ch


class PipeClient:
    def __init__(self, pipe_name, token):
        self._f = open_pipe(pipe_name)
        self._token = token
        self._next_id = 1

    def __enter__(self):
        return self

    def __exit__(self, exc_type, exc, tb):
        self.close()

    def close(self):
        if self._f is not None:
            try:
                self._f.close()
            finally:
                self._f = None

    def send(self, cmd):
        req_id = self._next_id
        self._next_id += 1
        req = json.dumps({"id": req_id, "token": self._token, "cmd": cmd}, ensure_ascii=False)
        self._f.write((req + "\n").encode("utf-8"))
        line = read_line(self._f)
        if line is None:
            raise RuntimeError(f"Console pipe closed while running '{cmd}'")
        resp = json.loads(line)
        if resp.get("id") != req_id:
            raise RuntimeError(f"Unexpected response id {resp.get('id')} (expected {req_id}) for '{cmd}'")
        if not resp.get("ok"):
            raise RuntimeError(f"Command '{cmd}' failed ({resp.get('code')}): {resp.get('error')}")
        return resp.get("data")


def fmt_num(val, digits=2):
    if val is None:
        return "n/a"
    return f"{float(val):.{digits}f}"


def extract_gpu_zones(data):
    zones = []
    if isinstance(data.get("gpuTop"), list):
        for item in data["gpuTop"]:
            if isinstance(item, dict) and "name" in item:
                zones.append((item["name"], item.get("avgMs")))
    elif isinstance(data.get("passes"), list):
        for item in data["passes"]:
            if isinstance(item, dict) and "name" in item and item.get("gpuMs") is not None:
                zones.append((item["name"], item.get("gpuMs")))
        zones.sort(key=lambda z: (-(z[1] or 0.0), z[0]))
    return zones


def print_sys_info(data):
    if not isinstance(data, dict):
        return
    print(
        f"[sys.info] api={data.get('api', '?')} | gpu={data.get('gpu', '?')} | "
        f"cores={data.get('physicalCores', '?')}/{data.get('logicalCores', '?')} | "
        f"jobThreads={data.get('jobThreads', '?')} | priority={data.get('priority', '?')}",
        flush=True,
    )


def print_perf_summary(label, kind, data):
    if not isinstance(data, dict):
        print(f"[{label}:{kind}] {data}", flush=True)
        return
    fps = fmt_num(data.get("fps"), 1)
    avg_ms = fmt_num(data.get("avgMs"), 2)
    p99_ms = fmt_num(data.get("p99Ms"), 2)
    gpu_frame_ms = fmt_num(data.get("gpuFrameMs"), 2)
    gpu_ms = fmt_num(data.get("gpuMs"), 2)
    present_swap = fmt_num(data.get("presentSwapMs"), 2)
    print(
        f"[{label}:{kind}] FPS={fps} | avgMs={avg_ms} | p99Ms={p99_ms} | "
        f"gpuFrameMs={gpu_frame_ms} | gpuMs={gpu_ms} | presentSwapMs={present_swap}",
        flush=True,
    )
    zones = extract_gpu_zones(data)
    if zones:
        zone_map = {name: val for name, val in zones}
        highlights = []
        for key in ("ui", "probe_gi"):
            if key in zone_map:
                highlights.append(f"{key}={fmt_num(zone_map[key], 2)}")
        top_parts = [f"{name}={fmt_num(val, 2)}" for name, val in zones[:8]]
        hl_text = f" (focus: {', '.join(highlights)})" if highlights else ""
        print(f"[{label}:{kind}] gpuTop{hl_text}: " + ", ".join(top_parts), flush=True)


def terminate_process(proc):
    if proc is None or proc.poll() is not None:
        return
    proc.terminate()
    try:
        proc.wait(timeout=5.0)
    except subprocess.TimeoutExpired:
        proc.kill()
        proc.wait(timeout=5.0)


def run_benchmark(args):
    root = repo_root()
    editor_dir = os.path.abspath(args.editor_dir or os.path.join(root, "Projeto Final"))
    exe_path = os.path.abspath(args.exe or os.path.join(editor_dir, "ToolEditor.exe"))
    if not os.path.isfile(exe_path):
        raise FileNotFoundError(f"ToolEditor executable not found: {exe_path}")

    settings_path = os.path.join(editor_dir, "editor_settings.json")
    had_settings = os.path.isfile(settings_path)
    backup_dir = tempfile.mkdtemp(prefix="tool_editor_bench_")
    backup_path = os.path.join(backup_dir, "editor_settings.json.bak")
    if had_settings:
        shutil.copy2(settings_path, backup_path)

    env = os.environ.copy()
    env["TOOL_GPU_TIMERS"] = "1"
    env["TOOL_SPIKE_LOG"] = "0"

    cmd = [
        exe_path,
        "--project",
        args.project,
        "--scene",
        args.scene,
        "--api",
        args.api,
        "--ui-gpu",
        "--console-server",
    ]

    proc = None
    session_file = None
    try:
        print(f"Launching full editor ({args.api}): {' '.join(cmd)}", flush=True)
        proc = subprocess.Popen(cmd, cwd=editor_dir, env=env)
        session_file, sess = wait_for_session(proc.pid, proc, timeout_s=args.timeout)

        with PipeClient(sess["pipe"], sess["token"]) as client:
            print_sys_info(client.send("sys.info"))
            client.send("feature.set vsync off")
            client.send("feature.set fpsLimit unlimited")

            if args.cmds:
                for i, raw_cmd in enumerate(args.cmds, start=1):
                    data = client.send(raw_cmd)
                    verb = raw_cmd.split()[0].lower() if raw_cmd.strip() else "cmd"
                    if verb in ("perf.snapshot", "perf.bench"):
                        print_perf_summary(f"custom#{i}", verb, data)
                    else:
                        print(f"[custom#{i}:{verb}] ok", flush=True)
            else:
                modes = [
                    ("gi_on", "feature.set gi.probes on"),
                    ("gi_off", "feature.set gi.probes off"),
                ]
                for mode_name, toggle_cmd in modes:
                    client.send(toggle_cmd)
                    snap = client.send(f"perf.snapshot frames={args.frames} warmup={args.warmup}")
                    print_perf_summary(mode_name, "perf.snapshot", snap)
                    bench = client.send(f"perf.bench quadros={args.frames}")
                    print_perf_summary(mode_name, "perf.bench", bench)
    finally:
        terminate_process(proc)
        if session_file and os.path.isfile(session_file):
            try:
                os.remove(session_file)
            except OSError:
                pass
        if had_settings and os.path.isfile(backup_path):
            shutil.copy2(backup_path, settings_path)
        elif not had_settings and os.path.isfile(settings_path):
            try:
                os.remove(settings_path)
            except OSError:
                pass
        shutil.rmtree(backup_dir, ignore_errors=True)


def parse_args(argv=None):
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("--project", default=".", help="Project folder passed to --project (default: '.')")
    ap.add_argument("--scene", default="Main", help="Scene name passed to --scene (default: 'Main')")
    ap.add_argument("--api", choices=("d3d12", "vulkan"), default="d3d12", help="Graphics API (default: d3d12)")
    ap.add_argument("--frames", type=int, default=120, help="Frames per measurement (default: 120)")
    ap.add_argument("--warmup", type=int, default=20, help="Warmup frames for perf.snapshot (default: 20)")
    ap.add_argument("--timeout", type=float, default=60.0, help="Session startup timeout in seconds (default: 60)")
    ap.add_argument("--ab-gi", action="store_true", help="Run A/B GI probes benchmark (default when --cmds is omitted)")
    ap.add_argument("--cmds", nargs="+", help="Optional custom console commands to run instead of A/B GI")
    ap.add_argument("--editor-dir", help="Override 'Projeto Final' working directory")
    ap.add_argument("--exe", help="Override path to ToolEditor.exe")
    return ap.parse_args(argv)


def main(argv=None):
    args = parse_args(argv)
    try:
        run_benchmark(args)
        return 0
    except Exception as exc:
        print(f"ERROR: {exc}", file=sys.stderr, flush=True)
        return 1


if __name__ == "__main__":
    sys.exit(main())
