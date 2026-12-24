#!/usr/bin/env python3
"""Confere se todo texto do editor existe nos pacotes de idioma (assets/lang).

Uso: python tools/editor/check_translations.py [--json saida.json]
Sai com 1 se faltar algum. Ve T("..."), tr("..."), as mensagens da barra de status (statusLine = "..." e "Mesh Editor: ...")
os avisos do Inspector em physics_*.cpp e a lista de ferramentas do painel MCP. Nao ve frases que chegam ao T() por variavel (listas de opcoes, dicas), nem
mensagens com valor no meio ("Tag renamed: A -> B" so tem o comeco conferido).
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
CALL = re.compile(r'\b(?:T|tr)\(\s*((?:"(?:\\.|[^"\\])*"\s*)+)\)')
STATUS = re.compile(r'\bstatusLine = ([^;]*);')
MESH = re.compile(r'"(Mesh Editor: [^"\\%]*\.)"')
SUMMARY = re.compile(r'\{"\w+",\s*"([^"]+)"\}')
NOTE = re.compile(r'\breturn "([A-Z][^"\\%]*\.)";')   # avisos do Inspector: physicsLinkProblem devolve a frase e T() a recebe por variavel
PART = re.compile(r'"((?:\\.|[^"\\])*)"')
COMMENT = re.compile(r'^\s*//')
ESC = {'n': '\n', 't': '\t', '"': '"', '\\': '\\', "'": "'"}
SKIP = {'ui_test.cpp'}   # testa de proposito uma frase que nao existe


def unescape(s):
    return re.sub(r'\\(.)', lambda m: ESC.get(m[1], m[0]), s)


def keys():
    out = {}
    d = ROOT / 'apps' / 'editor'
    for p in sorted(list(d.glob('*.hpp')) + list(d.glob('*.cpp'))):
        if p.name in SKIP or p.name.startswith('selftest'):
            continue
        text = '\n'.join(l for l in p.read_text(encoding='utf-8', errors='replace').split('\n') if not COMMENT.match(l))
        for m in CALL.finditer(text):
            out.setdefault(''.join(unescape(x) for x in PART.findall(m[1])), p.name)
        for m in STATUS.finditer(text):
            if re.match(r'(?:editor::)?T\("', m[1]):
                continue
            for part in re.finditer(r'"((?:\\.|[^"\\])*)"(\s*\+)?', m[1]):
                s = unescape(part[1])
                # Com um nome depois, translateMessage procura o comeco ate ": ".
                if len(s) > 3 and s[0].isupper() and (not part[2] or s.endswith(': ')):
                    out.setdefault(s, p.name)
        for m in MESH.finditer(text):
            out.setdefault(m[1], p.name)
        if p.name.startswith('physics_'):
            for m in NOTE.finditer(text):
                out.setdefault(m[1], p.name)
        if p.name == 'mcp_panel.hpp':
            for m in SUMMARY.finditer(text):
                out.setdefault(m[1], p.name)
    return out


def main():
    found = keys()
    missing = {}
    for pack in sorted((ROOT / 'assets' / 'lang').glob('*.json')):
        if pack.stem == 'en':   # ingles e a propria chave
            continue
        table = json.loads(pack.read_text(encoding='utf-8'))['strings']
        missing[pack.stem] = {k: f for k, f in found.items() if not table.get(k)}
    if '--json' in sys.argv:
        pathlib.Path(sys.argv[sys.argv.index('--json') + 1]).write_text(
            json.dumps(missing, ensure_ascii=False, indent=1), encoding='utf-8')
    total = 0
    for code, m in missing.items():
        total += len(m)
        print(f'{code}: {len(found)} frases no codigo, {len(m)} sem traducao')
        for k, f in list(m.items())[:20]:
            print(f'  {f}: {k!r}')
    return 1 if total else 0


if __name__ == '__main__':
    sys.exit(main())
