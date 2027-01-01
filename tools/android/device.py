#!/usr/bin/env python3
"""Celular no USB e emulador: lista, instala, abre e mostra o log do jogo. E o motor do botao "Run on device" do editor.

  python tools/android/device.py list
  python tools/android/device.py run jogo.apk --package com.malus.game [--serial X] [--seconds 20]
  python tools/android/device.py tap 300 500 [--serial X]
  python tools/android/device.py shot tela.png [--serial X]"""
import argparse
import os
import re
import subprocess
import sys
import time
from pathlib import Path

ACTIVITY = "com.malus.toolengine.GameActivity"
WHY = {"unauthorized": "aceite o aviso de Depuracao USB na tela do celular", "offline": "desligue e ligue o cabo"}


def parse_devices(text):
    """Saida de `adb devices -l` -> [(serie, estado, modelo)]."""
    found = []
    for line in text.splitlines():
        m = re.match(r"^(\S+)\s+(device|offline|unauthorized|recovery|bootloader)\b(.*)$", line)
        if m:
            model = re.search(r"model:(\S+)", m.group(3))
            found.append((m.group(1), m.group(2), model.group(1).replace("_", " ") if model else ""))
    return found


def choose(devices, serial=None):
    """Um aparelho pronto. Com mais de um, quem chama escolhe: nunca se instala no aparelho errado."""
    if serial:
        devices = [d for d in devices if d[0] == serial]
    ready = [d for d in devices if d[1] == "device"]
    if len(ready) == 1:
        return ready[0][0]
    if ready:
        sys.exit("ERRO: ha mais de um aparelho; use --serial com um destes: " + ", ".join(d[0] for d in ready))
    if devices:
        sys.exit(f"ERRO: {devices[0][0]} nao esta pronto ({devices[0][1]}): {WHY.get(devices[0][1], 'espere ele ligar')}")
    sys.exit("ERRO: nenhum aparelho. Ligue o celular no USB com a Depuracao USB ativa, ou abra o emulador")


class Adb:
    def __init__(self, sdk, serial=None):
        self.exe = str(sdk / "platform-tools" / ("adb.exe" if os.name == "nt" else "adb"))
        self.serial = serial

    def __call__(self, *args, binary=False, check=True):
        cmd = [self.exe, *(["-s", self.serial] if self.serial else []), *map(str, args)]
        done = subprocess.run(cmd, capture_output=True, timeout=300)
        if check and done.returncode:
            sys.exit(f"ERRO no adb {args[0]}: {(done.stdout + done.stderr).decode('utf-8', 'replace')[-1500:]}")
        return done.stdout if binary else done.stdout.decode("utf-8", "replace")


def run_game(adb, args):
    adb("install", "-r", args.apk)
    adb("logcat", "-c")
    adb("shell", "am", "force-stop", args.package)
    adb("shell", "am", "start", "-W", "-n", f"{args.package}/{ACTIVITY}")
    time.sleep(args.seconds)
    pid = adb("shell", "pidof", args.package, check=False).strip()
    print(adb("logcat", "-d", "-v", "brief", *([f"--pid={pid}"] if pid else ["-t", "400"])))
    if not pid:
        print(adb("logcat", "-d", "-b", "crash", check=False))
        sys.exit("ERRO: o jogo fechou sozinho; veja o log acima")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--sdk", type=Path, default=Path(os.environ.get("ANDROID_HOME", "C:/ANDROID/sdk")))
    p.add_argument("--serial")
    sub = p.add_subparsers(dest="what", required=True)
    sub.add_parser("list")
    r = sub.add_parser("run")
    r.add_argument("apk", type=Path)
    r.add_argument("--package", default="com.malus.game")
    r.add_argument("--seconds", type=float, default=15)
    t = sub.add_parser("tap")
    t.add_argument("x", type=int)
    t.add_argument("y", type=int)
    s = sub.add_parser("shot")
    s.add_argument("out", type=Path)
    for each in (r, t, s):
        each.add_argument("--serial", default=argparse.SUPPRESS)
    args = p.parse_args()
    adb = Adb(args.sdk)
    devices = parse_devices(adb("devices", "-l"))
    if args.what == "list":
        for serial, state, model in devices:
            print(f"{serial}\t{state}\t{model}")
        return
    adb.serial = choose(devices, args.serial)
    if args.what == "run":
        run_game(adb, args)
    elif args.what == "tap":
        adb("shell", "input", "tap", args.x, args.y)
    else:
        args.out.write_bytes(adb("exec-out", "screencap", "-p", binary=True))


if __name__ == "__main__":
    main()
