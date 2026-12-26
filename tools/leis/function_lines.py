#!/usr/bin/env python3
"""Lei 34: conta linhas por funcao C++ e sai com 1 se alguma passar do limite.

Uso: python tools/leis/function_lines.py [--max 80] arquivo...   |   --selftest
Conta da linha da assinatura ate a chave que fecha. Lambda dentro de funcao conta na de fora.
shortcut: leitura por chaves, sem compilar; chave dentro de R"(...)" ou de #if desbalanceado engana.
"""
import re
import sys

NOISE = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:\\.|[^"\\\n])*"|(?<![0-9A-Fa-f])\'(?:\\.|[^\'\\\n])+\'|^[ \t]*#(?:[^\n]*\\\n)*[^\n]*', re.S | re.M)
SCOPE = re.compile(r'^(?:template\s*<.*>\s*)?(?:inline\s+)?(?:namespace|class|struct|union|enum|extern)\b', re.S)


def blank(m):  # apaga o trecho e mantem a contagem de linhas
    return re.sub(r'[^\n]', ' ', m.group(0))


def closing(text, i):
    depth = 0
    for j in range(i, len(text)):
        depth += (text[j] == '{') - (text[j] == '}')
        if depth == 0:
            return j
    return len(text) - 1


def functions(source):
    """(nome, linha inicial, numero de linhas) de cada funcao."""
    text = NOISE.sub(blank, source.replace('\r\n', '\n'))
    out, start, i = [], 0, 0
    while i < len(text):
        c = text[i]
        if c == '{':
            raw = text[start:i]
            head = raw.strip()
            head = re.sub(r'^(?:(?:public|private|protected)\s*:\s*)+', '', head)
            paren = head.find('(')
            if paren >= 0 and re.search(r'\)\s*:(?!:)', head) and re.search(r'[\w>]$', head) and not re.search(r'\b(?:const|noexcept|override|final)$', head):
                i = closing(text, i) + 1   # chave de inicializador de membro: a assinatura continua
                continue
            is_scope = SCOPE.match(head) and not head.endswith(')')
            if not is_scope:
                end = closing(text, i)
                if paren >= 0 and '=' not in re.sub(r'operator\s*\S+', '', head[:paren]):
                    first = start + len(raw.rstrip()) - len(head)   # pula brancos e "public:"
                    line = text.count('\n', 0, first) + 1
                    name = (re.findall(r'[~\w:]+(?=\s*\()', head) or ['?'])[0]
                    out.append((name, line, text.count('\n', 0, end) + 1 - line + 1))
                i = end
            start = i + 1
        elif c in ';}':
            start = i + 1
        i += 1
    return out


def selftest():
    body = '  x();\n' * 10
    src = ('#define A {\nnamespace n {\nstruct S : B {\n public:\n  S() : a_{1}, b_(2) {\n' + body + '  }\n  int a_{0};\n};\n'
           '// {\ninline void f(int v = 0) {\n  auto g = [&] { s("}"); c(\'{\'); };\n  if (v) {\n' + body + '  }\n}\n'
           'const int t[] = {1, 2};\n}\n')
    got = [(name, size) for name, _, size in functions(src)]
    assert got == [('S', 12), ('f', 15)], got
    assert functions(src.replace('\n', '\r\n')) == functions(src)
    print('OK: function_lines')


def main(argv):
    if argv == ['--selftest']:
        selftest()
        return 0
    limit = 80
    if argv[:1] == ['--max']:
        limit, argv = int(argv[1]), argv[2:]
    if not argv:
        print(__doc__)
        return 2
    bad = 0
    for path in argv:
        with open(path, encoding='utf-8', errors='replace', newline='') as f:
            found = functions(f.read())
        for name, line, size in found:
            if size > limit:
                print(f'{path}:{line}: {name} tem {size} linhas (maximo {limit})')
                bad += 1
        print(f'{path}: {len(found)} funcoes, maior {max((s for _, _, s in found), default=0)}')
    return 1 if bad else 0


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
