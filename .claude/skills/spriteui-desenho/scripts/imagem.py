#!/usr/bin/env python3
"""Mede uma imagem PNG (8 bits, sem entrelacado) para copia-la em codigo. So biblioteca padrao.

imagem.py cores  a.png [n]        as n cores mais usadas
imagem.py caixas a.png [minimo]   areas lisas: x y largura altura cor (minimo = area em pixels)
imagem.py pixel  a.png x y        cor de um ponto
imagem.py compara a.png b.png     diferenca media e a regiao que mais difere
"""
import struct
import sys
import zlib
from collections import Counter

CHANNELS = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}


def unfilter(kind, row, prev, bpp):
    for i in range(len(row)):
        a = row[i - bpp] if i >= bpp else 0
        b, c = prev[i], prev[i - bpp] if i >= bpp else 0
        if kind == 1:
            add = a
        elif kind == 2:
            add = b
        elif kind == 3:
            add = (a + b) // 2
        else:
            p = a + b - c
            pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
            add = a if pa <= pb and pa <= pc else b if pb <= pc else c
        row[i] = (row[i] + add) & 255


def pixels(ctype, row, palette):
    n = CHANNELS[ctype]
    cells = [bytes(row[i:i + n]) for i in range(0, len(row), n)]
    if ctype == 3:
        return [palette[c[0]] for c in cells]
    return [(c[0],) * 3 if n < 3 else tuple(c[:3]) for c in cells]


def read(path):
    data = open(path, "rb").read()
    if data[:8] != b"\x89PNG\r\n\x1a\n":
        sys.exit(f"{path}: nao e PNG")
    at, body, palette, head = 8, b"", [], None
    while at < len(data):
        size, kind = struct.unpack(">I4s", data[at:at + 8])
        chunk = data[at + 8:at + 8 + size]
        if kind == b"IHDR":
            head = struct.unpack(">IIBBBBB", chunk)
        elif kind == b"PLTE":
            palette = [tuple(chunk[i:i + 3]) for i in range(0, size, 3)]
        elif kind == b"IDAT":
            body += chunk
        at += 12 + size
    w, h, depth, ctype, _, _, interlace = head
    if depth != 8 or interlace:
        sys.exit(f"{path}: so PNG de 8 bits sem entrelacado")
    raw, bpp = zlib.decompress(body), CHANNELS[ctype]
    stride, prev, rows = w * bpp, bytearray(w * bpp), []
    for y in range(h):
        kind = raw[y * (stride + 1)]
        row = bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        if kind:
            unfilter(kind, row, prev, bpp)
        rows.append(pixels(ctype, row, palette))
        prev = row
    return w, h, rows


def hexa(c):
    return "#%02x%02x%02x" % c


def runs(row):
    out, start = [], 0
    for x in range(1, len(row) + 1):
        if x == len(row) or row[x] != row[start]:
            out.append((start, x - start, row[start]))
            start = x
    return out


def boxes(rows, smallest):
    """Junta faixas iguais (mesmo x, largura e cor) de linhas seguidas."""
    live, done = {}, []
    for y, row in enumerate(rows + [[]]):
        now = {r for r in runs(row) if r[1] >= 4} if row else set()
        for r in [r for r in live if r not in now]:
            done.append((r[0], live.pop(r), r[1], r[2], y))
        for r in now:
            live.setdefault(r, y)
    found = [(x, top, w, bottom - top, c) for x, top, w, c, bottom in done if w * (bottom - top) >= smallest]
    return sorted(found, key=lambda b: (b[1], b[0]))


def compare(a, b):
    (wa, ha, ra), (wb, hb, rb) = a, b
    if (wa, ha) != (wb, hb):
        return f"tamanhos diferentes: {wa}x{ha} e {wb}x{hb}"
    cells, total = Counter(), 0
    for y in range(ha):
        for x in range(wa):
            d = max(abs(p - q) for p, q in zip(ra[y][x], rb[y][x]))
            total += d
            cells[(x // 32, y // 32)] += d
    (cx, cy), worst = cells.most_common(1)[0]
    return f"diferenca media {total / (wa * ha) / 2.55:.2f}% | pior regiao: x={cx * 32} y={cy * 32} 32x32 ({worst / 1024 / 2.55:.1f}%)"


def main(args):
    if len(args) < 2:
        sys.exit(__doc__)
    what, (w, h, rows) = args[0], read(args[1])
    if what == "cores":
        for c, n in Counter(p for row in rows for p in row).most_common(int(args[2]) if len(args) > 2 else 12):
            print(f"{hexa(c)} {100 * n / (w * h):.1f}%")
    elif what == "caixas":
        print(f"{w}x{h}")
        for x, y, bw, bh, c in boxes(rows, int(args[2]) if len(args) > 2 else 200)[:120]:
            print(x, y, bw, bh, hexa(c))
    elif what == "pixel" and len(args) == 4:
        print(hexa(rows[int(args[3])][int(args[2])]))
    elif what == "compara" and len(args) == 3:
        print(compare((w, h, rows), read(args[2])))
    else:
        sys.exit(__doc__)


if __name__ == "__main__":
    main(sys.argv[1:])
