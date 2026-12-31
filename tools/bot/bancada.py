#!/usr/bin/env python3
"""Bancada: copia de trabalho para programar enquanto o projeto compila.

  bancada.py criar            copia o projeto para ../bancada (codigo, testes, ferramentas, documentos)
  bancada.py status           o que mudou na bancada, no projeto, e o que mudou nos dois
  bancada.py atualizar        traz para a bancada o que mudou so no projeto
  bancada.py aplicar [filtro] leva para o projeto o que mudou na bancada (junta os dois lados quando da)
  bancada.py diff [filtro]    mostra a mudanca da bancada

Nada e apagado nem sobrescrito as cegas: o que os dois lados mudaram passa por `git merge-file`, e um conflito
fica so relatado, com o projeto intocado. `aplicar` recusa enquanto houver compilador rodando.
"""
import os, shutil, subprocess, sys, tempfile
from concurrent.futures import ThreadPoolExecutor

RAIZ = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
BANCADA = os.environ.get("MGE_BANCADA") or os.path.join(os.path.dirname(RAIZ), "bancada")


def git(*args):
    return subprocess.run(["git", "-C", RAIZ, *args], capture_output=True, check=True).stdout


def lista(raiz):
    """Caminhos do projeto que a bancada acompanha (rastreados e novos, sem os ignorados)."""
    nomes = git("ls-files", "-co", "--exclude-standard", "-z").decode("utf-8").split("\0")
    return sorted({n for n in nomes if n and os.path.isfile(os.path.join(raiz, n))})


def anda(pasta):
    achados = set()
    for dirpath, dirs, files in os.walk(pasta):
        dirs[:] = [d for d in dirs if d not in ("__pycache__", ".git")]
        achados.update(os.path.relpath(os.path.join(dirpath, f), pasta).replace("\\", "/") for f in files)
    return achados


def copia(origem, destino):
    os.makedirs(os.path.dirname(destino), exist_ok=True)
    shutil.copy2(origem, destino)


def le(caminho):
    with open(caminho, "rb") as f:
        return f.read()


def iguais(a, b):
    if not os.path.isfile(a) or not os.path.isfile(b):
        return os.path.isfile(a) == os.path.isfile(b)
    # Sempre pelo conteudo: tamanho e hora iguais nao provam nada, e errar aqui sobrescreveria o projeto.
    return os.path.getsize(a) == os.path.getsize(b) and le(a) == le(b)


class Bancada:
    def __init__(self, raiz=RAIZ, pasta=BANCADA, nomes=None):
        self.raiz, self.obra, self.base = raiz, os.path.join(pasta, "obra"), os.path.join(pasta, "base")
        self.nomes = nomes or (lambda: lista(raiz))

    def de(self, onde, nome):
        return os.path.join(onde, *nome.split("/"))

    def criar(self):
        if os.path.isdir(self.obra):
            raise SystemExit(f"a bancada ja existe: {self.obra} (use atualizar)")
        nomes = self.nomes()
        for n in nomes:
            copia(self.de(self.raiz, n), self.de(self.base, n))
            copia(self.de(self.raiz, n), self.de(self.obra, n))
        return len(nomes)

    def estado(self):
        """(mudou na bancada, mudou no projeto): apagados tambem contam."""
        todos = anda(self.obra) | anda(self.base) | set(self.nomes())
        def compara(n):
            obra, raiz, base = (self.de(x, n) for x in (self.obra, self.raiz, self.base))
            return n, not iguais(obra, base), not iguais(raiz, base)
        with ThreadPoolExecutor(8) as grupo:   # quase todo o tempo e espera de disco
            lados = list(grupo.map(compara, todos))
        return {n for n, a, _ in lados if a}, {n for n, _, p in lados if p}

    def atualizar(self):
        aqui, la = self.estado()
        for n in sorted(la - aqui):
            projeto = self.de(self.raiz, n)
            for alvo in (self.de(self.base, n), self.de(self.obra, n)):
                if os.path.isfile(projeto):
                    copia(projeto, alvo)
                elif os.path.isfile(alvo):
                    os.remove(alvo)
        return sorted(la - aqui), sorted(la & aqui)

    def junta(self, n):
        """Tres lados: projeto, base e bancada. Devolve os bytes juntados, ou None em conflito."""
        p, b, o = (self.de(x, n) for x in (self.raiz, self.base, self.obra))
        if not all(map(os.path.isfile, (p, b, o))):
            return None
        with tempfile.TemporaryDirectory() as t:   # o fim de linha do projeto vale; comparar em LF evita conflito falso
            dados = [le(x) for x in (p, b, o)]
            if any(b"\0" in d for d in dados):
                return None
            crlf = b"\r\n" in dados[0]
            nomes = []
            for k, d in enumerate(dados):
                nomes.append(os.path.join(t, str(k)))
                with open(nomes[-1], "wb") as f:
                    f.write(d.replace(b"\r\n", b"\n"))
            r = subprocess.run(["git", "merge-file", "-p", *nomes], capture_output=True)
            if r.returncode != 0:
                return None
            return r.stdout.replace(b"\n", b"\r\n") if crlf else r.stdout

    def aplicar(self, filtro=""):
        aqui, la = self.estado()
        levados, conflitos, apagados = [], [], []
        for n in sorted(x for x in aqui if filtro in x):
            obra, projeto = self.de(self.obra, n), self.de(self.raiz, n)
            if not os.path.isfile(obra):
                apagados.append(n)   # exclusao no projeto e decisao de quem coordena
                continue
            if n in la and not iguais(obra, projeto):
                junto = self.junta(n)
                if junto is None:
                    conflitos.append(n)
                    continue
                with open(obra, "wb") as f:
                    f.write(junto)
            copia(obra, projeto)
            copia(obra, self.de(self.base, n))
            levados.append(n)
        return levados, conflitos, apagados


def compilando():
    if os.name != "nt":
        return False
    r = subprocess.run(["tasklist", "/fo", "csv", "/nh"], capture_output=True, text=True, errors="replace").stdout.lower()
    return '"cl.exe"' in r or '"link.exe"' in r


def mostra(titulo, nomes):
    print(f"{titulo}: {len(nomes)}")
    for n in nomes[:60]:
        print("  " + n)


def main(argv):
    sys.stdout.reconfigure(encoding="utf-8")
    cmd = argv[0] if argv else ""
    filtro = argv[1] if len(argv) > 1 else ""
    b = Bancada()
    if cmd == "criar":
        print(f"{b.criar()} arquivos em {b.obra}")
        return 0
    if cmd not in ("status", "atualizar", "aplicar", "diff"):
        print(__doc__)
        return 2
    if not os.path.isdir(b.obra):
        print("nao ha bancada: rode `bancada.py criar`")
        return 1
    if cmd == "status":
        aqui, la = b.estado()
        mostra("so na bancada", sorted(aqui - la)); mostra("so no projeto", sorted(la - aqui)); mostra("nos dois", sorted(aqui & la))
    elif cmd == "atualizar":
        novos, dois = b.atualizar()
        mostra("trazidos do projeto", novos); mostra("mudaram nos dois (ficam para aplicar)", dois)
    elif cmd == "diff":
        for n in sorted(x for x in b.estado()[0] if filtro in x):
            subprocess.run(["git", "--no-pager", "diff", "--no-index", "--no-color", b.de(b.base, n), b.de(b.obra, n)])
    else:
        if compilando():
            print("ha compilador rodando: espere a build acabar para mexer no projeto")
            return 1
        levados, conflitos, apagados = b.aplicar(filtro)
        mostra("levados para o projeto", levados); mostra("CONFLITO, projeto intocado", conflitos)
        mostra("apagados na bancada, mantidos no projeto", apagados)
        return 1 if conflitos else 0
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
