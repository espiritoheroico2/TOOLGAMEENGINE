#!/usr/bin/env python3
"""Confere se os shaders da LightPrism em assets/shaders/lightprism continuam iguais aos de third_party/LightPrism/shaders.

A biblioteca (third_party) e a fonte: mude la e copie. Shader proprio da engine mora em assets/shaders/hlsl.
Uso: python3 tools/shaders/check_mirror.py   (sai com 1 se algum arquivo divergir)
"""
import pathlib, sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
LIB, COPY = ROOT / "third_party/LightPrism/shaders", ROOT / "assets/shaders/lightprism"

ruins = []
total = 0
for f in sorted(COPY.rglob("*.hlsl*")):
    rel = f.relative_to(COPY).as_posix()
    total += 1
    if not (LIB / rel).exists():
        ruins.append(rel)
        continue
    # O fim de linha pode variar com o git: so o conteudo conta.
    if f.read_bytes().replace(b"\r\n", b"\n") != (LIB / rel).read_bytes().replace(b"\r\n", b"\n"):
        ruins.append(rel)
for r in ruins:
    print(f"DIVERGE: {r} (diferente ou ausente em third_party/LightPrism/shaders)")
print(f"{total} shaders espelhados, {len(ruins)} divergentes")
sys.exit(1 if ruins or not total else 0)
