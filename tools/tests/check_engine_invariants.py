# Suite rapida de invariantes da ToolEngine (sem precisar de build C++).
# Uso:
#   python tools/tests/check_engine_invariants.py
#   python tools/tests/check_engine_invariants.py --self-test
from pathlib import Path
import re
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[2]

INCLUDE_EDITOR_RX = re.compile(r'^\s*#\s*include\s*["<](?:[^">]*\bapps/editor/|[^">]*\.\./editor/)', re.M)
FAKE_NORMAL_RX = re.compile(
    r'lerp\s*\(\s*-\s*[A-Za-z_]\w*\s*,\s*float3\s*\(\s*0(?:\.0+f?)?\s*,\s*1(?:\.0+f?)?\s*,\s*0(?:\.0+f?)?\s*\)\s*,\s*0\.35f?\s*\)'
)
BLOCK_COMMENT_RX = re.compile(r'/\*.*?\*/', re.S)
LINE_COMMENT_RX = re.compile(r'//[^\n]*')
PP_DIRECTIVE_RX = re.compile(r'^\s*#\s*(ifdef|ifndef|if|endif)\b', re.M)
BAD_CMAKE_RX = re.compile(r'\bCMAKE_MSVC_RUNTIME_LIBRARY\b|/std:c\+\+latest', re.I)
MD_LINK_RX = re.compile(r'\[[^\]]+\]\(([^)]+)\)')
FRESNEL_POW_RX = re.compile(r'\bpow\s*\(\s*1(?:\.0+f?|\.f)?\s*-\s*')
BUGCOUT_ROW_RX = re.compile(r'^\| (BUG-\d+) \|', re.M)
HLSL_FN_RX = re.compile(
    r'^[ \t]*(?:\[[^\]\n]*\]\s*)*(?:static\s+|inline\s+)*[\w]+\s+(\w+)\s*\(([^;{}]*)\)\s*(?::\s*\w+\s*)?\{',
    re.M,
)
DYN_HEAP_DEFAULT_RX = re.compile(r'^set\(\s*TOOL_DYNAMIC_HEAP_MB\s+"([^"]*)"\s+CACHE\b', re.M)
HLSL_OUT_PARAM_RX = re.compile(r'\bout\s+(?:const\s+)?\w+\s+(\w+)\s*(?:\[[^\]]*\])?')


def _read(path: Path) -> str:
    return path.read_text(encoding='utf-8', errors='ignore')


def check_layer_boundaries(root: Path) -> list[str]:
    """Leis 15/16: engine/ e apps/sandbox/ nao podem incluir apps/editor/."""
    errs: list[str] = []
    exts = {'.h', '.hpp', '.inl', '.cpp', '.cc'}
    for rel in ('engine', 'apps/sandbox'):
        base = root / rel
        if not base.exists():
            continue
        for p in base.rglob('*'):
            if p.suffix.lower() not in exts or not p.is_file():
                continue
            if INCLUDE_EDITOR_RX.search(_read(p)):
                errs.append(f'Fronteira violada (Lei 15/16): {p.relative_to(root).as_posix()}')
    return errs


def check_no_fake_rt_normal(root: Path) -> list[str]:
    """Evita regressao do BUG-040 (normal inventada com lerp(-dir, (0,1,0), 0.35))."""
    errs: list[str] = []
    exts = {'.hlsl', '.hlsli'}
    for rel in ('assets/shaders', 'third_party/LightPrism/shaders'):
        base = root / rel
        if not base.exists():
            continue
        for p in base.rglob('*'):
            if p.suffix.lower() not in exts or not p.is_file():
                continue
            if FAKE_NORMAL_RX.search(_read(p)):
                errs.append(f'Normal falsa RT/DDGI (BUG-040): {p.relative_to(root).as_posix()}')
    return errs


def check_hlsl_if_balance(root: Path) -> list[str]:
    """Confere balanco de #if/#ifdef/#ifndef vs #endif em HLSL/HLSLI."""
    errs: list[str] = []
    exts = {'.hlsl', '.hlsli'}
    for rel in ('assets/shaders', 'third_party/LightPrism/shaders'):
        base = root / rel
        if not base.exists():
            continue
        for p in base.rglob('*'):
            if p.suffix.lower() not in exts or not p.is_file():
                continue
            txt = LINE_COMMENT_RX.sub('', BLOCK_COMMENT_RX.sub('', _read(p)))
            depth = 0
            for m in PP_DIRECTIVE_RX.finditer(txt):
                kind = m.group(1)
                if kind == 'endif':
                    depth -= 1
                    if depth < 0:
                        errs.append(f'HLSL #endif excedente: {p.relative_to(root).as_posix()}')
                        break
                else:
                    depth += 1
            else:
                if depth != 0:
                    errs.append(f'HLSL #if/#endif desbalanceado (saldo {depth}): {p.relative_to(root).as_posix()}')
    return errs


def check_third_party_cmake(root: Path) -> list[str]:
    """Higiene C++23/CRT: terceiros nao sobrescrevem /MT nem ligam /std:c++latest."""
    errs: list[str] = []
    tp = root / 'third_party'
    if not tp.exists():
        return errs
    for p in sorted(tp.glob('*/CMakeLists.txt')):
        for i, line in enumerate(_read(p).splitlines(), 1):
            stripped = line.split('#', 1)[0]
            if BAD_CMAKE_RX.search(stripped):
                errs.append(f'CMake terceiro proibido: {p.relative_to(root).as_posix()}:{i}')
    return errs


def check_doc_links(root: Path) -> list[str]:
    """Confere links relativos de governanca em 00_MASTER e LISTA_DO_JUIZ."""
    errs: list[str] = []
    docs = (
        'docs/planos/00_MASTER_INDICE_E_ROADMAP.md',
        'docs/processos/LISTA_DO_JUIZ.md',
    )
    for rel in docs:
        p = root / rel
        if not p.exists():
            errs.append(f'Documento de governanca ausente: {rel}')
            continue
        for m in MD_LINK_RX.finditer(_read(p)):
            raw = m.group(1).strip()
            if not raw or raw.startswith(('http://', 'https://', 'mailto:', '#')):
                continue
            target = raw.split('#', 1)[0].strip()
            if not target:
                continue
            resolved = (p.parent / target).resolve()
            if not resolved.exists():
                errs.append(f'Link quebrado em {rel}: {raw}')
    return errs


def check_hlsl_fresnel_pow(root: Path) -> list[str]:
    """BUG-381: evita pow(1.0 - NdotV, ...) sem saturate/max (NaN em HLSL)."""
    errs: list[str] = []
    exts = {'.hlsl', '.hlsli'}
    for rel in ('assets/shaders', 'third_party/LightPrism/shaders'):
        base = root / rel
        if not base.exists():
            continue
        for p in base.rglob('*'):
            if p.suffix.lower() not in exts or not p.is_file():
                continue
            txt = LINE_COMMENT_RX.sub('', BLOCK_COMMENT_RX.sub('', _read(p)))
            for m in FRESNEL_POW_RX.finditer(txt):
                line = txt.count('\n', 0, m.start()) + 1
                errs.append(f'HLSL pow(1.0 - x) sem saturate/max (BUG-381): {p.relative_to(root).as_posix()}:{line}')
    return errs


def check_bugcout_unique_ids(root: Path) -> list[str]:
    """Integridade do BUGCOUT.md: nenhum ID BUG-NNN duplicado."""
    errs: list[str] = []
    p = root / 'docs/referencia/BUGCOUT.md'
    if not p.exists():
        return errs
    seen: set[str] = set()
    for m in BUGCOUT_ROW_RX.finditer(_read(p)):
        bid = m.group(1)
        if bid in seen:
            errs.append(f'BUGCOUT ID duplicado: {bid}')
        seen.add(bid)
    return errs


def check_root_dynamic_heap_default(root: Path) -> list[str]:
    """BUG-386: o padrao do cache TOOL_DYNAMIC_HEAP_MB na raiz tem de ser vazio, senao anula o 32 de rhi.hpp."""
    p = root / 'CMakeLists.txt'
    if not p.exists():
        return ['CMakeLists.txt da raiz ausente (BUG-386)']
    # So a linha de nivel zero: os set() indentados dentro da migracao nao sao o padrao.
    m = DYN_HEAP_DEFAULT_RX.search(_read(p))
    if m is None:
        return ['CMakeLists.txt da raiz sem padrao de TOOL_DYNAMIC_HEAP_MB (BUG-386)']
    if m.group(1) != '':
        return [f'Padrao de TOOL_DYNAMIC_HEAP_MB na raiz deve ser vazio, achado "{m.group(1)}" (BUG-386)']
    return []


def _hlsl_body(txt: str, open_brace: int) -> str:
    depth = 0
    for idx in range(open_brace, len(txt)):
        if txt[idx] == '{':
            depth += 1
        elif txt[idx] == '}':
            depth -= 1
            if depth == 0:
                return txt[open_brace + 1:idx]
    return ''


def check_hlsl_out_init(root: Path) -> list[str]:
    """Garante que todo parametro `out` seja inicializado antes de `return` em HLSL (BUG-064 / X4000)."""
    errs: list[str] = []
    exts = {'.hlsl', '.hlsli'}
    for rel in ('assets/shaders', 'Projeto Final/assets/shaders'):
        base = root / rel
        if not base.exists():
            continue
        for p in base.rglob('*'):
            if p.suffix.lower() not in exts or not p.is_file():
                continue
            txt = LINE_COMMENT_RX.sub('', BLOCK_COMMENT_RX.sub('', _read(p)))
            for m in HLSL_FN_RX.finditer(txt):
                outs = HLSL_OUT_PARAM_RX.findall(m.group(2))
                if not outs:
                    continue
                body = _hlsl_body(txt, m.end() - 1)
                for ret in re.finditer(r'\breturn\b', body):
                    pre = body[:ret.start()]
                    for param in outs:
                        if not re.search(rf'\b{re.escape(param)}\s*(?:\[[^\]]+\]\s*)?(?:\.\w+\s*)?=', pre):
                            line = txt.count('\n', 0, m.start()) + 1
                            errs.append(f'HLSL parametro out `{param}` nao inicializado antes de return (BUG-064): {p.relative_to(root).as_posix()}:{line}')
                            break
    return errs


def run_all(root: Path) -> list[str]:
    errs: list[str] = []
    for fn in (
        check_layer_boundaries,
        check_no_fake_rt_normal,
        check_hlsl_if_balance,
        check_third_party_cmake,
        check_doc_links,
        check_hlsl_fresnel_pow,
        check_bugcout_unique_ids,
        check_hlsl_out_init,
        check_root_dynamic_heap_default,
    ):
        errs.extend(fn(root))
    return errs


def _write(base: Path, rel: str, content: str) -> None:
    p = base / rel
    p.parent.mkdir(parents=True, exist_ok=True)
    p.write_text(content, encoding='utf-8')


def run_self_test() -> int:
    """Testa casos sinteticos positivos e negativos para cada invariante."""
    with tempfile.TemporaryDirectory() as td:
        r = Path(td)
        # Caso valido
        _write(r, 'engine/core/ok.hpp', '#include "tool/core/types.hpp"\n')
        _write(r, 'assets/shaders/ok.hlsl', '#ifdef FOO\nfloat3 n = float3(0,1,0);\n#endif\n')
        _write(r, 'third_party/Lib/CMakeLists.txt', '# CMAKE_MSVC_RUNTIME_LIBRARY comentario\nset(X 1)\n')
        _write(r, 'docs/planos/00_MASTER_INDICE_E_ROADMAP.md', '[ok](TARGET.md)\n[web](https://example.com)\n')
        _write(r, 'docs/planos/TARGET.md', 'ok\n')
        _write(r, 'docs/processos/LISTA_DO_JUIZ.md', '[ok](#sec)\n')
        _write(r, 'docs/referencia/BUGCOUT.md', '| BUG-001 | x | x | x | Corrigido | x |\n| BUG-002 | x | x | x | Aberto | x |\n')
        _write(r, 'CMakeLists.txt', 'set(TOOL_DYNAMIC_HEAP_MB "" CACHE STRING "Sobrescreve o heap")\n')
        if run_all(r):
            print('SELF-TEST FALHOU (caso positivo):', run_all(r))
            return 1

        # Casos negativos
        _write(r, 'engine/core/bad.cpp', '#include "apps/editor/editor_state.hpp"\n')
        _write(r, 'assets/shaders/fake.hlsl', 'float3 hitN = normalize(lerp(-dir, float3(0.0f, 1.0f, 0.0f), 0.35f));\n')
        _write(r, 'assets/shaders/unbal.hlsli', '#if defined(A)\nfloat x = 1;\n')
        _write(r, 'assets/shaders/fresnel.hlsl', 'float f = pow(1.0 - NdotV, 5.0);\n')
        _write(r, 'assets/shaders/out_uninit.hlsl', 'bool Probe(float t, out float d) {\n  if (t < 0.0) return false;\n  d = t;\n  return true;\n}\n')
        _write(r, 'third_party/BadLib/CMakeLists.txt', 'set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreadedDLL")\n')
        _write(r, 'docs/processos/LISTA_DO_JUIZ.md', '[quebrado](nao_existe.md)\n')
        _write(r, 'docs/referencia/BUGCOUT.md', '| BUG-001 | x | x | x | Aberto | x |\n| BUG-001 | x | x | x | Corrigido | x |\n')
        # BUG-386: padrao 64 na raiz anularia o 32 de rhi.hpp
        _write(r, 'CMakeLists.txt', 'set(TOOL_DYNAMIC_HEAP_MB "64" CACHE STRING "Sobrescreve o heap")\n')

        checks = [
            ('layer', check_layer_boundaries(r)),
            ('fake_normal', check_no_fake_rt_normal(r)),
            ('hlsl_if', check_hlsl_if_balance(r)),
            ('cmake', check_third_party_cmake(r)),
            ('doc_links', check_doc_links(r)),
            ('fresnel_pow', check_hlsl_fresnel_pow(r)),
            ('bugcout_ids', check_bugcout_unique_ids(r)),
            ('hlsl_out_init', check_hlsl_out_init(r)),
            ('dyn_heap_default', check_root_dynamic_heap_default(r)),
        ]
        failed = [name for name, res in checks if not res]
        if failed:
            print('SELF-TEST FALHOU (nao detectou):', failed)
            return 1
    print(f'check_engine_invariants --self-test: {len(checks)}/{len(checks)} invariantes OK')
    return 0


def main() -> int:
    if '--self-test' in sys.argv[1:]:
        return run_self_test()
    errs = run_all(ROOT)
    if errs:
        for e in errs:
            print('ERRO:', e)
        print(f'check_engine_invariants: {len(errs)} erro(s)')
        return 1
    print('check_engine_invariants: 0 erros (9 invariantes OK)')
    return 0


if __name__ == '__main__':
    raise SystemExit(main())
