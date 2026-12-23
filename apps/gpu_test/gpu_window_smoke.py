#!/usr/bin/env python3
"""Fumaca do ToolEditor em JANELA real: abre, monta uma cena, redimensiona, VSync, Play e fecha.

  python gpu_window_smoke.py d3d12|vulkan|opengl [--editor-dir "Projeto Final"] [--defeito matar|rhi]

Tudo roda numa copia do editor em pasta temporaria (settings, spikes.log, sessao e projeto ficam la).
--defeito injeta uma falha para provar que o teste reprova. Codigo de saida: 0 aprovado, 1 reprovado.
"""
import argparse
import ctypes
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import threading
import time
from ctypes import wintypes as w

AQUI = os.path.dirname(os.path.abspath(__file__))
RAIZ = os.environ.get("TOOL_REPO") or os.path.dirname(os.path.dirname(AQUI))
sys.path.insert(0, os.path.join(RAIZ, "tools"))
import bench_open_editor as b  # noqa: E402  (sessao e pipe do Console)

u = ctypes.windll.user32
u.SetProcessDpiAwarenessContext(ctypes.c_void_p(-4))  # sem isto, com escala do Windows, a leitura da tela sai deslocada
k = ctypes.windll.kernel32
CACHE = os.path.join(tempfile.gettempdir(), "tool_smoke_shadercache")
ERRO_RHI = re.compile(r"TOOL-E1\d\d|Vulkan device is lost")


class Falha(Exception):
    pass


def prender_ao_pai(proc):
    """Job com KILL_ON_JOB_CLOSE: se o ctest matar o Python, o editor nao fica orfao."""
    class Basico(ctypes.Structure):
        _fields_ = [("t1", ctypes.c_int64), ("t2", ctypes.c_int64), ("flags", w.DWORD), ("minws", ctypes.c_size_t),
                    ("maxws", ctypes.c_size_t), ("procs", w.DWORD), ("afinidade", ctypes.c_size_t),
                    ("prio", w.DWORD), ("classe", w.DWORD)]

    class Estendido(ctypes.Structure):
        _fields_ = [("basico", Basico), ("io", ctypes.c_uint64 * 6), ("mem", ctypes.c_size_t * 4)]

    k.CreateJobObjectW.restype = w.HANDLE
    k.SetInformationJobObject.argtypes = [w.HANDLE, ctypes.c_int, ctypes.c_void_p, w.DWORD]
    k.AssignProcessToJobObject.argtypes = [w.HANDLE, w.HANDLE]
    job = k.CreateJobObjectW(None, None)
    info = Estendido()
    info.basico.flags = 0x2000
    k.SetInformationJobObject(job, 9, ctypes.byref(info), ctypes.sizeof(info))
    k.AssignProcessToJobObject(job, int(proc._handle))
    return job  # o handle vive enquanto o Python viver


def janela(pid):
    achadas = []

    @ctypes.WINFUNCTYPE(w.BOOL, w.HWND, w.LPARAM)
    def cada(h, _):
        p, r = w.DWORD(), w.RECT()
        u.GetWindowThreadProcessId(h, ctypes.byref(p))
        u.GetWindowRect(h, ctypes.byref(r))
        if p.value == pid and u.IsWindowVisible(h):
            achadas.append(((r.right - r.left) * (r.bottom - r.top), h))
        return True

    u.EnumWindows(cada, 0)
    return max(achadas, key=lambda a: a[0])[1] if achadas else None


def area_cliente(h):
    r = w.RECT()
    u.GetClientRect(h, ctypes.byref(r))
    return r.right, r.bottom


def tons_na_tela(h):
    """Cores diferentes que o usuario ve na janela. O OpenGL ja apresentou sem erro com a tela congelada na abertura."""
    g = ctypes.windll.gdi32
    for f in (g.CreateCompatibleDC, g.CreateCompatibleBitmap, g.SelectObject, u.GetDC):
        f.restype = ctypes.c_void_p
    larg, alt = area_cliente(h)
    canto = w.POINT(0, 0)
    u.ClientToScreen(h, ctypes.byref(canto))
    tela = ctypes.c_void_p(u.GetDC(None))
    dc = ctypes.c_void_p(g.CreateCompatibleDC(tela))
    bmp = ctypes.c_void_p(g.CreateCompatibleBitmap(tela, larg, alt))
    velho = ctypes.c_void_p(g.SelectObject(dc, bmp))
    copiou = g.BitBlt(dc, 0, 0, larg, alt, tela, canto.x, canto.y, 0x00CC0020)
    g.SelectObject(dc, velho)
    cab = (ctypes.c_uint32 * 10)(40, larg, 0x100000000 - alt, 1 | 32 << 16)  # BITMAPINFOHEADER, de cima para baixo
    px = (ctypes.c_uint32 * (larg * alt))()
    linhas = g.GetDIBits(dc, bmp, 0, alt, px, cab, 0)
    g.DeleteObject(bmp)
    g.DeleteDC(dc)
    u.ReleaseDC(None, tela)
    if not copiou or not linhas:
        raise Falha("nao consegui ler a tela (sessao bloqueada?)")
    return len(set(px[::97]))


class Teste:
    def __init__(self, proc):
        self.proc = proc
        self.estourou = None

    def passo(self, nome, prazo, fn):
        t = time.monotonic()

        def matar():
            self.estourou = nome
            self.proc.kill()  # destrava a leitura do pipe

        relogio = threading.Timer(prazo, matar)
        relogio.start()
        try:
            r = fn()
        except Exception as e:
            raise Falha(self.motivo(nome, e))
        finally:
            relogio.cancel()
        if self.estourou or self.proc.poll() is not None:
            raise Falha(self.motivo(nome, "processo encerrado"))
        print(f"  ok {nome} ({time.monotonic() - t:.1f} s)", flush=True)
        return r

    def motivo(self, nome, e):
        if self.estourou:
            return f"passo '{self.estourou}' passou do prazo"
        try:
            self.proc.wait(timeout=2)
        except subprocess.TimeoutExpired:
            return f"passo '{nome}': {e}"
        return f"processo morreu no passo '{nome}' (codigo {self.proc.returncode})"


def roteiro(t, cli, api, defeito):
    def quadros(n=30):
        r = cli.send(f"perf.bench {n}")
        if not r or not r.get("fps"):
            raise Falha(f"perf.bench sem quadros: {r}")

    def cena():
        cli.send("obj.create SmokeCubo shape=cube")
        cli.send("obj.create SmokeEsfera shape=sphere")
        cli.send("scene.save")
        nomes = json.dumps(cli.send("scene.list"))
        if "SmokeCubo" not in nomes or "SmokeEsfera" not in nomes:
            raise Falha("cena de teste nao apareceu no scene.list")
        quadros()

    t.passo("sys.info", 10, lambda: confere_api(cli.send("sys.info"), api))
    t.passo("cena", 20, cena)
    if defeito == "matar":
        t.proc.kill()
    h = t.passo("janela", 5, lambda: janela(t.proc.pid) or sem_janela())

    def redimensionar():
        tamanhos = set()
        u.ShowWindow(h, 1)  # SW_NORMAL: maximizada ignora SetWindowPos
        for largura, altura in ((1000, 640), (1280, 760), (820, 560)):
            u.SetWindowPos(h, 0, 40, 40, largura, altura, 0x14)
            time.sleep(0.2)
            print(f"    tamanho {largura}x{altura}", flush=True)
            quadros(10)
            tamanhos.add(area_cliente(h))
        for modo in (3, 6, 9):  # maximiza, minimiza, restaura
            print(f"    ShowWindow {modo}", flush=True)
            u.ShowWindow(h, modo)
            time.sleep(0.4)
        u.ShowWindow(h, 1)
        quadros()
        if len(tamanhos) < 3:
            raise Falha(f"a janela nao mudou de tamanho: {tamanhos}")

    t.passo("redimensionar", 20, redimensionar)

    def tela():
        u.SetWindowPos(h, -1, 0, 0, 0, 0, 0x13)  # por cima das outras, sem roubar o foco
        time.sleep(0.4)
        tons = tons_na_tela(h)
        u.SetWindowPos(h, -2, 0, 0, 0, 0, 0x13)
        print(f"    {tons} tons", flush=True)
        if tons < 150:  # medido: 540 com a interface, 27 com a tela parada na abertura
            raise Falha(f"a tela mostra so {tons} tons: o editor desenha, mas o usuario nao ve")

    t.passo("tela", 10, tela)

    def vsync():
        for estado in ("on", "off", "on", "off"):
            cli.send(f"feature.set vsync {estado}")
            quadros(20)

    t.passo("vsync", 20, vsync)

    def play():
        for _ in range(2):
            cli.send("play")
            quadros()
            if not cli.send("scene.info").get("playing"):
                raise Falha("scene.info nao indica Play")
            cli.send("stop")
            quadros(10)
            if cli.send("scene.info").get("playing"):
                raise Falha("o Play nao parou")

    t.passo("play", 20, play)

    def fechar():
        u.PostMessageW(h, 0x10, 0, 0)  # WM_CLOSE abre o modal "Sair"; Enter confirma
        fim = time.monotonic() + 12
        while time.monotonic() < fim and t.proc.poll() is None:
            time.sleep(0.5)
            u.PostMessageW(h, 0x100, 0x0D, 0x001C0001)
            u.PostMessageW(h, 0x101, 0x0D, 0xC01C0001)
        return t.proc.wait(timeout=1)

    # fora do t.passo: aqui o processo DEVE sair
    cod = fechar()
    if cod != 0:
        raise Falha(f"codigo de saida {cod} ao fechar")
    print("  ok fechar (codigo 0)", flush=True)


def confere_api(info, api):
    if {"opengl": "gles"}.get(api, api) not in str(info.get("api", "")).lower().replace("direct3d", "d3d").replace(" ", ""):
        raise Falha(f"API pedida {api}, aberta {info.get('api')}")


def sem_janela():
    raise Falha("o editor nao tem janela visivel")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("api", choices=("d3d12", "vulkan", "opengl"))
    ap.add_argument("--editor-dir", default=os.path.join(RAIZ, "Projeto Final"))
    ap.add_argument("--defeito", choices=("matar", "rhi"))
    a = ap.parse_args()
    inicio = time.monotonic()
    tmp = tempfile.mkdtemp(prefix="tool_smoke_")
    ed, proj = os.path.join(tmp, "ed"), os.path.join(tmp, "proj")
    log = os.path.join(tmp, "editor.log")
    motivo, proc, cache_tmp = None, None, ""
    try:
        os.makedirs(ed)
        for nome in os.listdir(a.editor_dir):
            if nome.lower().endswith((".exe", ".dll")):
                shutil.copy2(os.path.join(a.editor_dir, nome), ed)
        shutil.copytree(os.path.join(a.editor_dir, "assets"), os.path.join(ed, "assets"))
        cache_tmp = os.path.join(tmp, "ToolEngine", "shadercache")
        if os.path.isdir(CACHE):
            shutil.copytree(CACHE, cache_tmp)
        with open(os.path.join(ed, "editor_settings.json"), "w") as f:
            json.dump({"language": "en", "vsync": False}, f)
        env = dict(os.environ, LOCALAPPDATA=tmp, APPDATA=tmp, USERPROFILE=tmp)
        os.environ["LOCALAPPDATA"] = tmp  # onde o wait_for_session procura
        k.SetErrorMode(0x8003)  # sem caixas de erro do Windows segurando o filho
        cmd = [os.path.join(ed, "ToolEditor.exe"), "--project", proj, "--api", a.api, "--console-server"]
        with open(log, "wb") as saida:
            proc = subprocess.Popen(cmd, cwd=ed, env=env, stdout=saida, stderr=subprocess.STDOUT)
        job = prender_ao_pai(proc)
        print(f"{a.api}: pid {proc.pid}", flush=True)
        t = Teste(proc)
        sess = t.passo("abrir", 90, lambda: b.wait_for_session(proc.pid, proc, 95)[1])
        with t.passo("pipe", 10, lambda: b.PipeClient(sess["pipe"], sess["token"])) as cli:
            roteiro(t, cli, a.api, a.defeito)
    except Falha as e:
        motivo = str(e)
    except Exception as e:
        motivo = repr(e)
    finally:
        if proc and proc.poll() is None:
            proc.kill()  # so o processo que este teste abriu
            proc.wait(timeout=10)

    texto = open(log, encoding="utf-8", errors="replace").read() if os.path.isfile(log) else ""
    if a.defeito == "rhi":
        texto += "\n[erro] TOOL-E150 [gpu] linha injetada por --defeito rhi\n"
    erros = [linha[:200] for linha in texto.splitlines() if ERRO_RHI.search(linha)]
    if erros:
        motivo = (motivo + "; " if motivo else "") + f"{len(erros)} erro(s) da RHI no log"
    if motivo:
        print(f"REPROVADO ({a.api}): {motivo}")
        for linha in erros[:5]:
            print("   ", linha)
        print("--- fim do log ---")
        print("\n".join(texto.splitlines()[-15:]))
    else:
        print(f"APROVADO ({a.api}) em {time.monotonic() - inicio:.1f} s; avisos da RHI: {texto.count('TOOL-W150')}")
    if not motivo and os.path.isdir(cache_tmp):
        shutil.copytree(cache_tmp, CACHE, dirs_exist_ok=True)
    shutil.rmtree(tmp, ignore_errors=True)
    return 1 if motivo else 0


if __name__ == "__main__":
    sys.exit(main())
