"""Laboratorio do mge_bot: roda codigo suspeito preso (tempo, RAM e processos) e aplica 'virus' em copias, nunca no projeto.

Preso quer dizer: Job Object do Windows com teto de RAM e de processos, que mata tudo no fim. NAO isola disco nem rede:
rode so codigo que voce leu.
"""
from __future__ import annotations

import argparse
import ctypes
from dataclasses import dataclass
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[2]
MAX_SECONDS, MAX_RAM_MB, MAX_PROCS = 120, 4096, 16
STILL_ACTIVE = 259
LEAK_HEADER = """#pragma once
#include <crtdbg.h>
#include <cstdlib>
namespace { struct LabLeak { LabLeak() {
  _CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_FILE); _CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);
  _CrtSetDbgFlag(_CRTDBG_ALLOC_MEM_DF | _CRTDBG_LEAK_CHECK_DF); } } labLeak; }
"""


@dataclass
class Result:
    verdict: str      # OK, FALHOU, TEMPO, MEMORIA, QUEBROU
    code: int
    seconds: float
    peak_mb: float
    output: str


class _Basic(ctypes.Structure):
    _fields_ = [("PerProcessUserTimeLimit", ctypes.c_int64), ("PerJobUserTimeLimit", ctypes.c_int64), ("LimitFlags", ctypes.c_uint32),
                ("MinimumWorkingSetSize", ctypes.c_size_t), ("MaximumWorkingSetSize", ctypes.c_size_t), ("ActiveProcessLimit", ctypes.c_uint32),
                ("Affinity", ctypes.c_size_t), ("PriorityClass", ctypes.c_uint32), ("SchedulingClass", ctypes.c_uint32)]


class _Limits(ctypes.Structure):
    _fields_ = [("Basic", _Basic), ("IoInfo", ctypes.c_uint64 * 6), ("ProcessMemoryLimit", ctypes.c_size_t), ("JobMemoryLimit", ctypes.c_size_t),
                ("PeakProcessMemoryUsed", ctypes.c_size_t), ("PeakJobMemoryUsed", ctypes.c_size_t)]


class Job:
    """Teto de RAM e de processos; fechar o objeto mata tudo o que ainda estiver nele."""
    KILL_ON_CLOSE, JOB_MEMORY, ACTIVE_PROCESS, NO_CRASH_BOX = 0x2000, 0x200, 0x8, 0x400
    INFO_CLASS = 9

    def __init__(self, ram_mb: int) -> None:
        self.k32 = ctypes.WinDLL("kernel32", use_last_error=True)
        self.k32.CreateJobObjectW.restype = ctypes.c_void_p
        self.handle = ctypes.c_void_p(self.k32.CreateJobObjectW(None, None))
        lim = _Limits()
        lim.Basic.LimitFlags = self.KILL_ON_CLOSE | self.JOB_MEMORY | self.ACTIVE_PROCESS | self.NO_CRASH_BOX
        lim.Basic.ActiveProcessLimit = MAX_PROCS
        lim.JobMemoryLimit = ram_mb * 1024 * 1024
        if not self.k32.SetInformationJobObject(self.handle, self.INFO_CLASS, ctypes.byref(lim), ctypes.sizeof(lim)):
            raise OSError(ctypes.get_last_error(), "nao consegui limitar a RAM: nada foi executado")

    def adopt(self, proc: subprocess.Popen) -> None:
        if not self.k32.AssignProcessToJobObject(self.handle, ctypes.c_void_p(int(proc._handle))):  # noqa: SLF001
            proc.kill()
            raise OSError(ctypes.get_last_error(), "nao consegui prender o processo: ele foi encerrado")

    def peak_mb(self) -> float:
        lim = _Limits()
        self.k32.QueryInformationJobObject(self.handle, self.INFO_CLASS, ctypes.byref(lim), ctypes.sizeof(lim), None)
        return lim.PeakJobMemoryUsed / 1048576

    def close(self) -> None:
        if self.handle:
            self.k32.CloseHandle(self.handle)
            self.handle = None


def _resume(proc: subprocess.Popen) -> None:
    ctypes.WinDLL("ntdll").NtResumeProcess(ctypes.c_void_p(int(proc._handle)))  # noqa: SLF001


def _verdict(code: int | None, peak: float, ram_mb: int) -> str:
    if code is None:
        return "TEMPO"
    if code != 0 and peak >= ram_mb * 0.9:
        return "MEMORIA"
    return "OK" if code == 0 else "QUEBROU" if code < 0 or code >= 0x80000000 else "FALHOU"


def run_caged(cmd: list[str], cwd: Path, seconds: int, ram_mb: int, env: dict | None = None) -> Result:
    """Nasce suspenso, entra na jaula e so entao comeca a rodar."""
    seconds, ram_mb = min(seconds, MAX_SECONDS), min(ram_mb, MAX_RAM_MB)
    job = Job(ram_mb)
    log = cwd / "saida.txt"
    start = time.monotonic()
    try:
        with log.open("wb") as out:
            proc = subprocess.Popen(cmd, cwd=cwd, stdout=out, stderr=subprocess.STDOUT, stdin=subprocess.DEVNULL, env=env, creationflags=0x4)
            job.adopt(proc)
            _resume(proc)
            try:
                code: int | None = proc.wait(timeout=seconds)
            except subprocess.TimeoutExpired:
                code = None
            took, peak = time.monotonic() - start, job.peak_mb()
            job.close()
            proc.wait()
    finally:
        job.close()
    text = log.read_bytes()[-20000:].decode("utf-8", errors="replace")
    return Result(_verdict(code, peak, ram_mb), STILL_ACTIVE if code is None else code, took, peak, text)


def msvc_env() -> dict[str, str]:
    where = Path(os.environ.get("ProgramFiles(x86)", "C:/Program Files (x86)")) / "Microsoft Visual Studio/Installer/vswhere.exe"
    root = subprocess.run([str(where), "-latest", "-property", "installationPath"], capture_output=True, text=True, check=True).stdout.strip()
    bat = Path(root) / "VC/Auxiliary/Build/vcvars64.bat"
    dump = subprocess.run(f'cmd /d /s /c ""{bat}" >nul && set"', capture_output=True, text=True, errors="replace", check=True).stdout
    return dict(line.split("=", 1) for line in dump.splitlines() if "=" in line)


def include_dirs() -> list[Path]:
    dirs = [d for d in sorted((ROOT / "engine").glob("*/include")) if d.is_dir()]
    dirs += [d for d in sorted((ROOT / "third_party").glob("*/include")) if d.is_dir()]
    return dirs + [ROOT / "engine/particles_ecs/gpu/include", ROOT / "tests", ROOT / "apps/editor"]


def compile_cpp(sources: list[Path], box: Path, env: dict, first_dirs: list[Path], leaks: bool = False) -> tuple[Path | None, str]:
    exe = box / "prova.exe"
    flags = ["/nologo", "/std:c++23preview", "/EHsc", "/utf-8", "/bigobj", "/W3", "/D_CRT_SECURE_NO_WARNINGS", "/DNOMINMAX"]
    if leaks:
        (box / "lab_leak.hpp").write_text(LEAK_HEADER, encoding="ascii")
        flags += ["/MTd", "/Od", f"/FI{box / 'lab_leak.hpp'}"]
    else:
        flags += ["/MT", "/O1", "/fsanitize=address", "/Zi", f"/Fd{box / 'prova.pdb'}"]
    cmd = ["cl.exe", *flags, *[f"/I{d}" for d in first_dirs + include_dirs()], *map(str, sources), f"/Fo{box}\\", f"/Fe{exe}"]
    rsp = box / "cl.rsp"
    rsp.write_text("\n".join(subprocess.list2cmdline([c]) for c in cmd[1:]), encoding="utf-8-sig")
    cl = shutil.which("cl.exe", path=env.get("Path") or env.get("PATH"))
    if not cl:
        return None, "cl.exe nao encontrado"
    done = subprocess.run([cl, f"@{rsp}"], cwd=box, env=env, capture_output=True, text=True, errors="replace", timeout=600)
    return (exe if done.returncode == 0 and exe.is_file() else None), done.stdout + done.stderr


def report(res: Result, title: str, lines: int = 25) -> None:
    print(f"{title}: {res.verdict} (codigo {res.code & 0xFFFFFFFF:#x}, {res.seconds:.1f} s, pico {res.peak_mb:.0f} MB)")
    keep = [ln for ln in res.output.splitlines() if ln.strip() and "[ OK ]" not in ln]
    for ln in keep[-lines:]:
        print("  " + ln[:200])


def _errors(log: str) -> str:
    bad = [ln for ln in log.splitlines() if re.search(r"error [A-Z]+\d+", ln)]
    return "\n".join((bad or log.splitlines())[:12])


def _box() -> tempfile.TemporaryDirectory:
    return tempfile.TemporaryDirectory(prefix="mge_lab_", ignore_cleanup_errors=True)


def cmd_run(a: argparse.Namespace) -> int:
    src = Path(a.file).resolve()
    with _box() as tmp:
        box = Path(tmp)
        if src.suffix == ".py":
            res = run_caged([sys.executable, "-I", str(src)], box, a.tempo, a.ram)
        else:
            env = msvc_env()
            exe, log = compile_cpp([src], box, env, [], a.vazamento)
            if not exe:
                print("NAO COMPILOU:\n" + _errors(log))
                return 2
            res = run_caged([str(exe)], box, a.tempo, a.ram, env)
        if a.vazamento and "Detected memory leaks" in res.output:
            res.verdict = "VAZOU"
        report(res, "lab")
        return 0 if res.verdict == "OK" else 1


def infected_copy(target: Path, old: str, new: str, box: Path) -> tuple[Path, Path]:
    """Copia com o defeito. Cabecalho vai para uma pasta que o compilador le antes da do projeto."""
    text = target.read_bytes().decode("utf-8").replace("\r\n", "\n")
    if text.count(old) != 1:
        raise SystemExit(f"o trecho aparece {text.count(old)} vezes em {target.name}; tem de aparecer 1 vez")
    parts = target.relative_to(ROOT).parts
    tail = Path(*parts[parts.index("include") + 1:]) if "include" in parts else Path(target.name)
    overlay = box / "infectado"
    copy = overlay / tail
    copy.parent.mkdir(parents=True, exist_ok=True)
    copy.write_text(text.replace(old, new), encoding="utf-8")
    return copy, overlay


def cmd_virus(a: argparse.Namespace) -> int:
    target, test = (ROOT / a.file).resolve(), (ROOT / a.teste).resolve()
    extra = [(ROOT / f).resolve() for f in a.fonte]
    main = [ROOT / "tests/main.cpp"] if "TEST(" in test.read_text(encoding="utf-8", errors="replace") else []
    env = msvc_env()
    outcome: dict[str, Result] = {}
    for name in ("limpo", "infectado"):
        with _box() as tmp:
            box = Path(tmp)
            sources, first = [test, *main, *extra], []
            if name == "infectado":
                copy, overlay = infected_copy(target, a.troca, a.por, box)
                first = [overlay, target.parent]
                sources = [copy if s == target else s for s in sources]
            exe, log = compile_cpp(sources, box, env, first)
            if not exe:
                print(f"{name}: NAO COMPILOU, nada foi provado\n{_errors(log)}")
                return 2
            outcome[name] = run_caged([str(exe)], box, a.tempo, a.ram, env)
            report(outcome[name], name, 8)
        if name == "limpo" and outcome[name].verdict != "OK":
            print("O teste ja falha sem o virus: conserte isso antes.")
            return 2
    caught = outcome["infectado"].verdict != "OK"
    print("VIRUS PEGO: o teste percebe este defeito." if caught else "VIRUS SOBREVIVEU: nenhum teste desta lista percebe este defeito. Ponto cego.")
    return 0 if caught else 1


def _limits(p: argparse.ArgumentParser) -> None:
    p.add_argument("--tempo", type=int, default=20, help=f"Segundos (teto {MAX_SECONDS})")
    p.add_argument("--ram", type=int, default=1024, help=f"MB (teto {MAX_RAM_MB})")


def register(sub: argparse._SubParsersAction) -> None:
    p = sub.add_parser("lab", help="Compila e roda um .cpp ou .py suspeito, preso em tempo e RAM")
    p.add_argument("file")
    p.add_argument("--vazamento", action="store_true", help="Relatorio de memoria nao liberada (sem isto: AddressSanitizer)")
    _limits(p)
    p.set_defaults(func=cmd_run)
    p = sub.add_parser("virus", help="Poe um defeito numa COPIA e diz se o teste percebe")
    p.add_argument("file", help="Arquivo do projeto que recebe o defeito (na copia)")
    p.add_argument("--troca", required=True, help="Trecho exato, unico no arquivo")
    p.add_argument("--por", required=True, help="Trecho com o defeito")
    p.add_argument("--teste", required=True, help="tests/test_x.cpp ou um .cpp com main()")
    p.add_argument("--fonte", nargs="*", default=[], help="Outros .cpp que o teste precisa")
    _limits(p)
    p.set_defaults(func=cmd_virus)
