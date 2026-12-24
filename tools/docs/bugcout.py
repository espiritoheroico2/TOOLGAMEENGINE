# Recalcula os numeros de docs/referencia/BUGCOUT.md a partir da lista de bugs do proprio arquivo.
# Uso: python tools/docs/bugcout.py [--check]   (--check so confere e sai com 1 se os numeros estiverem velhos)
import collections
import re
import subprocess
import sys

FILE = "docs/referencia/BUGCOUT.md"
FIXED, PARTIAL, OPEN, RECHECK, SUSPECT = "Corrigido", "Parcial", "Aberto", "Reconferir", "Suspeita"
STATES = (FIXED, PARTIAL, OPEN, RECHECK)
BEGIN, END = "<!-- numeros: inicio -->", "<!-- numeros: fim -->"
ROW = re.compile(r"^\| (BUG|SUS)-\d+ \| ([^|]+) \| ([^|]+) \| ([^|]+) \| ([^|]+) \| ([^|]+) \|\s*$")


def git(*args):
    return subprocess.run(["git", *args], capture_output=True, text=True, check=True).stdout


def number(value):
    return f"{value:.1f}".replace(".", ",")


def table(title, groups):
    lines = [f"| {title} | Identificados | Corrigidos | Parciais | Abertos | A reconferir | Taxa de correção |",
             "|---|---:|---:|---:|---:|---:|---:|"]
    for name, count in groups:
        total = sum(count[s] for s in STATES)
        cells = " | ".join(str(count[s]) for s in STATES)
        lines.append(f"| {name} | {total} | {cells} | {number(100 * count[FIXED] / total)}% |")
    return lines


def main():
    text = open(FILE, encoding="utf-8", newline="").read()
    rows = [m.groups() for m in map(ROW.match, text.splitlines()) if m]
    bugs = [r for r in rows if r[0] == "BUG"]
    bad = [r for r in rows if r[4].strip() not in STATES + (SUSPECT,)]
    if not bugs or bad:
        sys.exit(f"{FILE}: lista vazia ou estado desconhecido: {bad[:3]}")
    total, area, period = collections.Counter(), {}, {}
    for _, when, where, _, state, _ in bugs:
        state = state.strip()
        total[state] += 1
        area.setdefault(where.strip(), collections.Counter())[state] += 1
        key = "2026-12" if when.startswith("2026-12") else "Versões 0.4 a 1.0"
        period.setdefault(key, collections.Counter())[state] += 1
    dates = git("log", "--format=%ad", "--date=short").split()
    days, commits, found = len(set(dates)), len(dates), len(bugs)
    out = [BEGIN, "", "| Medida | Valor |", "|---|---:|",
           f"| **Bugs identificados** | **{found}** |",
           f"| **Bugs corrigidos** | **{total[FIXED]}** ({number(100 * total[FIXED] / found)}%) |",
           f"| Corrigidos em parte | {total[PARTIAL]} |",
           f"| Abertos | {total[OPEN]} |",
           f"| Antigos, a reconferir | {total[RECHECK]} |",
           f"| Suspeitas sem prova (fora da conta) | {len(rows) - found} |",
           f"| **Taxa de ocorrência por dia de trabalho** | **{number(found / days)}** ({days} dias com commit) |",
           f"| **Taxa de ocorrência a cada 100 commits** | **{number(100 * found / commits)}** ({commits} commits) |", "",
           "### Por área", "", *table("Área", sorted(area.items(), key=lambda g: -sum(g[1].values()))), "",
           "### Por período", "", *table("Período", sorted(period.items(), reverse=True)), "", END]
    fresh = text[:text.index(BEGIN)] + "\n".join(out) + text[text.index(END) + len(END):]
    if "--check" in sys.argv:
        sys.exit(0 if fresh == text else f"{FILE}: numeros velhos; rode python tools/docs/bugcout.py")
    open(FILE, "w", encoding="utf-8", newline="").write(fresh)
    print(f"{found} bugs, {total[FIXED]} corrigidos, {total[OPEN]} abertos")


if __name__ == "__main__":
    main()
