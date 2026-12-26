"""Mede o acoplamento de uma classe grande: quantos campos (nome_) cada funcao toca.

Uso: python tools/leis/coupling.py <arquivo> <classe> [regex_do_grupo ...]
Le o texto, sem compilar: serve para comparar antes e depois da mesma classe, nao como numero exato.
"""
import collections
import re
import sys

FIELD = re.compile(r'\b[a-z]\w*_\b')
METHOD = re.compile(r'  (?!//|if|for|return|else|struct|enum|using)[\w:<>,&\* \[\]]*?\b(\w+)\(')


def methods(text):
    """Funcoes do primeiro nivel da classe: [nome, linhas, campos]."""
    out, current, depth, opened = [], None, 0, False
    for line in text.split('\n'):
        if depth < 0:
            break
        if depth == 1:
            m = METHOD.match(line)
            if m and ('{' in line or not line.rstrip().endswith(';')):
                current, opened = [m.group(1), 0, set()], False
                out.append(current)
        if current is not None:
            current[1] += 1
            current[2] |= set(FIELD.findall(line))
        opened = opened or '{' in line
        depth += line.count('{') - line.count('}')
        if depth == 1 and opened:
            current = None   # fechou a funcao: os campos declarados depois nao sao dela
        if depth == 0 and out:
            break   # fim da classe
    return out


def main():
    if len(sys.argv) < 3:
        sys.exit(__doc__)
    path, name, groups = sys.argv[1], sys.argv[2], sys.argv[3:]
    lines = open(path, encoding='utf-8').read().split('\n')
    start = next((i for i, l in enumerate(lines) if re.match(rf'(class|struct) {re.escape(name)}\b.*\{{', l)), None)
    if start is None:
        sys.exit(f'classe {name} nao encontrada em {path}')
    fns = methods(re.sub(r'//.*', '', '\n'.join(lines[start:])))
    fields = set().union(*(f[2] for f in fns)) if fns else set()
    print(f'{name}: {len(fields)} campos tocados, {len(fns)} funcoes')
    for fn, size, used in sorted(fns, key=lambda f: -len(f[2]))[:10]:
        print(f'  {fn}: {size} linhas, {len(used)} campos')
    for g in groups:
        hit = {x for x in fields if re.search(g, x, re.I)}
        users = [f for f in fns if f[2] & hit]
        own = sum(len(f[2] & hit) * 2 >= len(f[2]) for f in users)
        print(f'  grupo {g}: {len(hit)} campos, {len(users)} funcoes, {own} quase so deste grupo')


if __name__ == '__main__':
    main()
