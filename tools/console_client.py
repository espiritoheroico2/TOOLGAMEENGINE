#!/usr/bin/env python3
"""Cliente de teste do canal externo do Console do ToolEngine (somente biblioteca padrao, Windows).

Le a sessao gravada pelo editor (%LOCALAPPDATA%\\ToolEngine\\console\\session-<pid>.json), abre o pipe nomeado,
manda UMA linha JSON por comando e imprime a linha JSON da resposta.

Exemplos:
  python tools/console_client.py --project "C:\\Meu Jogo" "profiler.stats"
  python tools/console_client.py --pid 1234 "camera.orbit quadros=300"
  python tools/console_client.py --pid 1234 --repeat 100 "echo oi"        (100 pedidos na mesma conexao)
  python tools/console_client.py --pid 1234 --token errado "profiler.stats" (para testar a recusa)

Saida: a resposta do servidor. Codigo de saida 0 se "ok":true, 1 se o servidor respondeu ok:false, 2 em erro de conexao.
O editor so abre o canal com --console-server.
"""
import argparse
import json
import os
import sys
import time


def session_dir():
    base = os.environ.get("LOCALAPPDATA") or os.path.expanduser("~")
    return os.path.join(base, "ToolEngine", "console")


def norm(p):
    return os.path.normcase(os.path.normpath(p)) if p else ""


def find_session(pid, project):
    d = session_dir()
    if not os.path.isdir(d):
        sys.exit("pasta de sessoes nao existe: %s (o editor foi aberto com --console-server?)" % d)
    cands = []
    for name in os.listdir(d):
        if not (name.startswith("session-") and name.endswith(".json")):
            continue
        path = os.path.join(d, name)
        try:
            with open(path, "r", encoding="utf-8") as f:
                data = json.load(f)
        except (OSError, ValueError):
            continue
        cands.append((os.path.getmtime(path), data))
    if pid is not None:
        cands = [c for c in cands if c[1].get("pid") == pid]
    elif project:
        cands = [c for c in cands if norm(c[1].get("project")) == norm(project)]
    if not cands:
        sys.exit("nenhuma sessao encontrada (use --pid ou --project; o editor precisa estar com --console-server)")
    cands.sort(key=lambda c: c[0], reverse=True)
    return cands[0][1]


def open_pipe(name, tries=100):
    last = None
    for _ in range(tries):
        try:
            return open(name, "r+b", buffering=0)
        except OSError as e:   # o servidor recria a instancia do pipe entre clientes: tenta de novo
            last = e
            time.sleep(0.05)
    sys.exit("nao consegui abrir %s: %s" % (name, last))


def read_line(f):
    buf = bytearray()
    while True:
        ch = f.read(1)
        if not ch:
            return None if not buf else buf.decode("utf-8", "replace")
        if ch == b"\n":
            return buf.decode("utf-8", "replace")
        buf += ch


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--pid", type=int, help="pid do editor")
    ap.add_argument("--project", help="pasta do projeto (acha a sessao mais nova com esse project)")
    ap.add_argument("--token", help="token (padrao: o da sessao); so para testar recusa")
    ap.add_argument("--repeat", type=int, default=1, help="repete o mesmo comando N vezes na mesma conexao")
    ap.add_argument("--quiet", action="store_true", help="com --repeat, imprime so o resumo")
    ap.add_argument("cmd", help="linha de comando do Console")
    a = ap.parse_args()
    if a.pid is None and not a.project:
        ap.error("informe --pid ou --project")

    sess = find_session(a.pid, a.project)
    token = a.token if a.token is not None else sess["token"]
    f = open_pipe(sess["pipe"])
    ok_all = True
    t0 = time.time()
    got = 0
    with f:
        for i in range(1, a.repeat + 1):
            req = json.dumps({"id": i, "token": token, "cmd": a.cmd}, ensure_ascii=False)
            f.write((req + "\n").encode("utf-8"))
            line = read_line(f)
            if line is None:
                print("conexao encerrada pelo servidor apos %d resposta(s)" % got, file=sys.stderr)
                return 2
            got += 1
            try:
                resp = json.loads(line)
            except ValueError:
                print("resposta invalida: %r" % line, file=sys.stderr)
                return 2
            if resp.get("id") != i:
                print("id inesperado: %r (esperado %d)" % (resp.get("id"), i), file=sys.stderr)
                return 2
            ok_all = ok_all and bool(resp.get("ok"))
            if not (a.quiet and a.repeat > 1):
                print(line)
    if a.repeat > 1:
        print("%d pedidos, %d respostas em %.2f s" % (a.repeat, got, time.time() - t0))
    return 0 if ok_all else 1


if __name__ == "__main__":
    sys.exit(main())
