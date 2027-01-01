#!/usr/bin/env python3
"""Monta o APK de um projeto da ToolEngine sem Gradle: scripts, Java, arquivos do jogo, alinhamento e assinatura.

  python tools/android/build_apk.py --project "C:/Jogos/Meu Jogo" --lib out-android/apps/editor/libmain.so --out jogo.apk

Sem --keystore usa a chave de teste do Android (~/.android/debug.keystore) e cria uma se faltar. Uma chave propria pede a senha
pela variavel TOOL_KEYSTORE_PASS: ela nunca aparece na linha de comando nem em arquivo do projeto."""
import argparse
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
HERE = Path(__file__).resolve().parent
MASK = (1 << 64) - 1
PLATFORM = 26   # igual ao minSdkVersion do manifesto
ABIS = {"arm64-v8a": "aarch64", "x86_64": "x86_64"}   # nome da pasta no APK -> alvo do clang


def api_version(root=ROOT):
    text = (root / "engine/core/include/tool/core/native_script_api.hpp").read_text(encoding="utf-8")
    return int(re.search(r"#define TOOL_SCRIPT_API_VERSION (\d+)u", text).group(1))


def script_name(source, api):
    """Mesma conta de scriptSourceHash (script_compiler.hpp): FNV-1a de 64 bits do texto, misturado com a versao da API."""
    h = 0xCBF29CE484222325
    for byte in source:
        h = ((h ^ byte) * 0x100000001B3) & MASK
    h ^= (api * 0x9E3779B97F4A7C15) & MASK
    return "libscript_%016x.so" % (h or 1)


def run(cmd, **kw):
    done = subprocess.run([str(c) for c in cmd], capture_output=True, text=True, errors="replace", **kw)
    if done.returncode:
        sys.exit(f"ERRO em {Path(str(cmd[0])).name}:\n{(done.stdout + done.stderr)[-4000:]}")
    return done.stdout


def newest(folder):
    found = sorted((p for p in folder.iterdir() if p.is_dir()), key=lambda p: [int(x) for x in re.findall(r"\d+", p.name)])
    if not found:
        sys.exit(f"ERRO: nada instalado em {folder}")
    return found[-1]


class Kit:
    """Caminhos do SDK, do NDK e do Java."""

    def __init__(self, sdk, jdk):
        exe = ".exe" if os.name == "nt" else ""
        tools = newest(sdk / "build-tools")
        host = next((newest(sdk / "ndk") / "toolchains/llvm/prebuilt").iterdir())
        self.clang, self.strip = host / f"bin/clang++{exe}", host / f"bin/llvm-strip{exe}"
        self.aapt2, self.zipalign = tools / f"aapt2{exe}", tools / f"zipalign{exe}"
        self.d8, self.apksigner = tools / "lib/d8.jar", tools / "lib/apksigner.jar"
        self.android = newest(sdk / "platforms") / "android.jar"
        self.java, self.javac, self.keytool = (jdk / f"bin/{n}{exe}" for n in ("java", "javac", "keytool"))
        for path in vars(self).values():
            if not path.exists():
                sys.exit(f"ERRO: nao achei {path}")


def script_files(project, applied=None):
    """`applied`: pasta com os textos ja com os valores do Inspector (sceneScriptSources). O nome da .so sai do texto, entao com ela
    os arquivos crus do projeto nao servem: o jogo procuraria outra biblioteca."""
    return sorted(applied.glob("*.cpp")) if applied else sorted(project.rglob("*.tool.cpp"))


def compile_scripts(kit, files, libs, api, abi="arm64-v8a"):
    names = []
    for src in files:
        source = src.read_bytes()
        name = script_name(source, api)
        run([kit.clang, f"--target={ABIS[abi]}-linux-android{PLATFORM}", "-std=c++20", "-O2", "-shared", "-fPIC", "-static-libstdc++",
             "-Wl,-z,max-page-size=16384", "-I", ROOT / "engine/core/include", src, "-o", libs / name])
        names.append((src.name, name))
    return names


def compile_java(kit, work):
    classes = work / "classes"
    sources = [*(ROOT / "third_party/SDL3/android-project/app/src/main/java").rglob("*.java"), *(HERE / "java").rglob("*.java")]
    run([kit.javac, "-nowarn", "-source", "11", "-target", "11", "-encoding", "UTF-8", "-classpath", kit.android, "-d", classes, *sources])
    jar = work / "classes.jar"
    with zipfile.ZipFile(jar, "w") as z:
        for c in classes.rglob("*.class"):
            z.write(c, c.relative_to(classes).as_posix())
    run([kit.java, "-cp", kit.d8, "com.android.tools.r8.D8", "--release", "--min-api", PLATFORM, "--lib", kit.android, "--output", work, jar])
    return work / "classes.dex"


def pack_game(project, assets, out):
    """assets/ da engine e o projeto em Data/Project, como no jogo exportado no PC. Ocultos e .bak ficam de fora."""
    with zipfile.ZipFile(out, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as z:
        for base, inside in ((assets, "assets"), (project, "Data/Project")):
            for f in sorted(base.rglob("*")):
                rel = f.relative_to(base)
                if f.is_file() and f.suffix != ".bak" and not any(p.startswith(".") for p in rel.parts):
                    z.write(f, f"{inside}/{rel.as_posix()}")


def manifest(args):
    text = (HERE / "AndroidManifest.xml").read_text(encoding="utf-8")
    label = args.label.replace("&", "&amp;").replace("<", "&lt;").replace('"', "&quot;")
    for key, value in (("PACKAGE", args.package), ("LABEL", label), ("VERSION_CODE", str(args.version_code)), ("VERSION_NAME", args.version_name),
                       ("ORIENTATION", args.orientation), ("DEBUG", "false" if args.release else "true")):
        text = text.replace(f"@{key}@", value)
    return text


def signing(kit, args):
    if args.keystore:
        if not os.environ.get("TOOL_KEYSTORE_PASS"):
            sys.exit("ERRO: ponha a senha da chave na variavel TOOL_KEYSTORE_PASS")
        return ["--ks", args.keystore, "--ks-pass", "env:TOOL_KEYSTORE_PASS"]
    store = Path.home() / ".android/debug.keystore"   # senha publica, igual em todo Android SDK: so serve para teste
    if not store.exists():
        store.parent.mkdir(exist_ok=True)
        run([kit.keytool, "-genkeypair", "-keystore", store, "-storepass", "android", "-keypass", "android", "-alias", "androiddebugkey",
             "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000", "-dname", "CN=Android Debug,O=Android,C=US"])
    return ["--ks", store, "--ks-pass", "pass:android"]


def build(args):
    if not re.fullmatch(r"[a-z][a-z0-9_]*(\.[a-z][a-z0-9_]*)+", args.package):
        sys.exit("ERRO: --package precisa ser como com.estudio.jogo, em minusculas")
    kit, api = Kit(args.sdk, args.jdk), api_version()
    with tempfile.TemporaryDirectory(prefix="tool_apk_") as tmp:
        work = Path(tmp)
        libs, data = work / "lib" / args.abi, work / "data"
        libs.mkdir(parents=True)
        data.mkdir()
        scripts = compile_scripts(kit, script_files(args.project, args.scripts), libs, api, args.abi)
        run([kit.strip, "--strip-unneeded", args.lib, "-o", libs / "libmain.so"])
        pack_game(args.project, args.assets, data / "game.zip")
        (work / "AndroidManifest.xml").write_text(manifest(args), encoding="utf-8")
        raw, aligned = work / "raw.apk", work / "aligned.apk"
        run([kit.aapt2, "link", "-I", kit.android, "--manifest", work / "AndroidManifest.xml", "-A", data, "-0", "zip", "-o", raw])
        with zipfile.ZipFile(raw, "a", zipfile.ZIP_DEFLATED) as z:
            z.write(compile_java(kit, work), "classes.dex")
            for so in sorted(libs.iterdir()):
                z.write(so, f"lib/{args.abi}/{so.name}")
        run([kit.zipalign, "-P", "16", "-f", "4", raw, aligned])
        run([kit.java, "-jar", kit.apksigner, "sign", *signing(kit, args), "--out", args.out, aligned])   # assinar vem sempre por ultimo
        run([kit.java, "-jar", kit.apksigner, "verify", args.out])
    print(f"{args.out}: {args.out.stat().st_size / 1e6:.1f} MB, {len(scripts)} scripts")
    for src, name in scripts:
        print(f"  {src} -> {name}")


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("--project", type=Path, required=True, help="pasta do projeto do jogo")
    p.add_argument("--lib", type=Path, required=True, help="libmain.so compilada para a mesma --abi")
    p.add_argument("--abi", choices=sorted(ABIS), default="arm64-v8a", help="arm64-v8a: celular; x86_64: emulador no PC, sem traducao")
    p.add_argument("--out", type=Path, required=True)
    p.add_argument("--assets", type=Path, default=ROOT / "assets")
    p.add_argument("--scripts", type=Path, help="pasta com os textos dos scripts ja com os valores do Inspector")
    p.add_argument("--package", default="com.malus.game")
    p.add_argument("--label", default="ToolEngine Game")
    p.add_argument("--version-code", type=int, default=1)
    p.add_argument("--version-name", default="1.0")
    p.add_argument("--orientation", default="sensorLandscape")
    p.add_argument("--release", action="store_true", help="sem depuracao; use com --keystore")
    p.add_argument("--keystore")
    p.add_argument("--sdk", type=Path, default=Path(os.environ.get("ANDROID_HOME", "C:/ANDROID/sdk")))
    p.add_argument("--jdk", type=Path, default=Path(os.environ["JAVA_HOME"]) if os.environ.get("JAVA_HOME") else None)
    args = p.parse_args()
    args.jdk = args.jdk or newest(Path("C:/ANDROID/jdk"))
    build(args)


if __name__ == "__main__":
    main()
